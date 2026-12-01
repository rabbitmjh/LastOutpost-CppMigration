import assert from 'node:assert/strict';
import { appendFile, mkdtemp, readFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { runMigration, summarize } from './assistant.mjs';

async function options(t, overrides = {}) {
  const logDir = await mkdtemp(join(tmpdir(), 'outpost-migration-'));
  t.after(() => rm(logDir, { recursive: true, force: true }));
  return { taskId: 'score', model: 'test-model', prompt: 'score prompt', apiKey: 'test-key',
    logDir, maxOutputTokens: 100, attempts: 1, ...overrides };
}

function completed(usage) {
  return Response.json({
    id: 'resp_fixture',
    model: 'test-model-snapshot',
    status: 'completed',
    output: [
      { type: 'reasoning' },
      { type: 'message', content: [{ type: 'output_text', text: 'int score = 0;' }] },
    ],
    usage,
  });
}

test('posts the selected input and logs a retry and the completed response', async t => {
  const task = await options(t, { attempts: 2 });
  let calls = 0;
  const result = await runMigration(task, async (url, init) => {
    assert.equal(url, 'https://api.openai.com/v1/responses');
    assert.deepEqual(JSON.parse(init.body), {
      model: 'test-model', input: 'score prompt', max_output_tokens: 100, store: false,
      truncation: 'disabled',
    });
    calls++;
    if (calls === 1) {
      return Response.json({ error: { code: 'rate_limit_exceeded' } },
        { status: 429, headers: { 'Retry-After': '0', 'x-request-id': 'req_fixture' } });
    }
    return completed({
      input_tokens: 12, input_tokens_details: { cached_tokens: 0 },
      output_tokens: 8, output_tokens_details: { reasoning_tokens: 2 }, total_tokens: 20,
    });
  }, async waitMs => assert.equal(waitMs, 0));
  assert.equal(calls, 2);
  assert.equal(await readFile(result.draft, 'utf8'), 'int score = 0;\n');
  const records = (await readFile(result.ledger, 'utf8')).trim().split('\n').map(JSON.parse);
  assert.equal(records.length, 4);
  assert.equal(records[1].request_id, 'req_fixture');
  assert.equal(records[1].usage, null);
  assert.equal(records[3].usage.cached_input_tokens, 0);
  assert.equal(records[3].usage.reasoning_output_tokens, 2);
  assert.equal(records[3].response_model, 'test-model-snapshot');
  assert.doesNotMatch(JSON.stringify(records), /test-key|score prompt/);
  const report = await summarize(task.logDir);
  assert.equal(report.attempts, 2);
  assert.equal(report.usage_missing, 1);
  assert.equal(report.known_tokens.total_tokens, 20);
});

test('keeps absent usage and interrupted attempts unmeasured', async t => {
  const task = await options(t);
  const result = await runMigration(task, async () => completed(undefined));
  await appendFile(result.ledger, '{"event":"started","attempt":2,"task_id":"score"}\n{"event":');
  const report = await summarize(task.logDir);
  assert.equal(report.attempts, 2);
  assert.equal(report.unfinished, 1);
  assert.equal(report.usage_missing, 2);
  assert.equal(report.known_tokens.total_tokens, null);
});

test('records reported usage from an incomplete response without writing a draft', async t => {
  const task = await options(t);
  await assert.rejects(runMigration(task, async () => Response.json({
    status: 'incomplete', usage: { input_tokens: 5, output_tokens: 100, total_tokens: 105 },
  })), /incomplete/);
  assert.equal((await summarize(task.logDir)).known_tokens.total_tokens, 105);
});

test('does not repeat an ambiguous transport failure or exhausted quota', async t => {
  const task = await options(t, { attempts: 3 });
  let calls = 0;
  await assert.rejects(runMigration(task, async () => {
    calls++;
    throw new DOMException('test timeout', 'TimeoutError');
  }), /request_timeout/);
  await assert.rejects(runMigration(task, async () => {
    calls++;
    return Response.json({ error: { code: 'insufficient_quota' } }, { status: 429 });
  }), /HTTP 429/);
  const report = await summarize(task.logDir);
  assert.equal(calls, 2);
  assert.equal(report.usage_missing, 2);
  assert.equal(report.tasks.length, 1);
  assert.equal(report.known_tokens.total_tokens, null);
});
