import { randomUUID } from 'node:crypto';
import { appendFile, mkdir, readFile, readdir, writeFile } from 'node:fs/promises';
import { join, resolve } from 'node:path';
import { setTimeout as delay } from 'node:timers/promises';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

const endpoint = 'https://api.openai.com/v1/responses';
const defaultDir = fileURLToPath(new URL('../../Saved/MigrationAI/', import.meta.url));
const usageFields = [
  'input_tokens', 'cached_input_tokens', 'cache_write_input_tokens',
  'output_tokens', 'reasoning_output_tokens', 'total_tokens',
];

function count(value) {
  return Number.isSafeInteger(value) && value >= 0 ? value : null;
}

function readUsage(usage) {
  if (!usage || typeof usage !== 'object') return null;
  return {
    input_tokens: count(usage.input_tokens),
    cached_input_tokens: count(usage.input_tokens_details?.cached_tokens),
    cache_write_input_tokens: count(usage.input_tokens_details?.cache_write_tokens),
    output_tokens: count(usage.output_tokens),
    reasoning_output_tokens: count(usage.output_tokens_details?.reasoning_tokens),
    total_tokens: count(usage.total_tokens),
  };
}

function retryDelay(headers, attempt) {
  const header = headers.get('retry-after');
  if (header === null) return 500 * 2 ** (attempt - 1);
  const seconds = Number(header);
  const time = Number.isFinite(seconds) ? seconds * 1000 : Date.parse(header) - Date.now();
  return Number.isFinite(time) ? Math.max(0, time) : 500 * 2 ** (attempt - 1);
}

async function request(body, apiKey, fetchResponse) {
  let response;
  try {
    response = await fetchResponse(endpoint, {
      method: 'POST',
      headers: { Authorization: 'Bearer ' + apiKey, 'Content-Type': 'application/json' },
      body: JSON.stringify(body),
      signal: AbortSignal.timeout(120_000),
      redirect: 'error',
    });
  } catch (error) {
    const outcome = error.name === 'TimeoutError' || error.name === 'AbortError'
      ? 'request_timeout' : 'transport_error';
    return { outcome };
  }

  let data;
  try {
    data = await response.json();
  } catch {
    return { response, outcome: response.ok ? 'invalid_json' : 'http_error' };
  }

  if (!response.ok) return { response, data, outcome: 'http_error' };
  const text = (Array.isArray(data?.output) ? data.output : [])
    .filter(item => item?.type === 'message' && Array.isArray(item.content))
    .flatMap(item => item.content)
    .filter(part => part?.type === 'output_text' && typeof part.text === 'string')
    .map(part => part.text).join('\n');
  if (data?.status !== 'completed' || !text.trim()) {
    return { response, data, outcome: data?.status === 'incomplete' ? 'incomplete' : 'no_completed_text' };
  }
  return { response, data, text, outcome: 'completed' };
}

export async function runMigration(options, fetchResponse = fetch, wait = delay) {
  const { taskId, model, prompt, apiKey, logDir, maxOutputTokens, attempts } = options;
  const runId = randomUUID();
  const runDir = join(logDir, runId);
  await mkdir(logDir, { recursive: true });
  await mkdir(runDir);
  const ledger = join(runDir, 'usage.jsonl');

  for (let attempt = 1; attempt <= attempts; attempt++) {
    const metadata = { task_id: taskId, run_id: runId, attempt, requested_model: model };
    await appendFile(ledger, JSON.stringify({
      ...metadata, event: 'started', timestamp: new Date().toISOString(),
    }) + '\n', { flush: true });
    const result = await request({
      model, input: prompt, max_output_tokens: maxOutputTokens, store: false,
      truncation: 'disabled',
    }, apiKey, fetchResponse);
    const { response, data, outcome } = result;
    const status = response?.status ?? null;
    const usage = readUsage(data?.usage);
    await appendFile(ledger, JSON.stringify({
      ...metadata,
      event: 'finished',
      timestamp: new Date().toISOString(),
      outcome,
      http_status: status,
      request_id: response?.headers.get('x-request-id') ?? null,
      response_id: data?.id ?? null,
      response_model: data?.model ?? null,
      usage,
      usage_note: usage === null ? (response ? 'response_omitted_usage' : outcome) : null,
    }) + '\n', { flush: true });

    if (outcome === 'completed') {
      const draftPath = join(runDir, 'draft.md');
      await writeFile(draftPath, result.text + '\n', { flag: 'wx' });
      return { draft: draftPath, ledger };
    }

    const retryable = status === 408 || status === 429 || (status >= 500 && status <= 599);
    if (attempt === attempts || !retryable || data?.error?.code === 'insufficient_quota') {
      throw new Error(`Attempt ${attempt} ended with ${outcome}${status ? ' (HTTP ' + status + ')' : ''}. Ledger: ${ledger}`);
    }
    const waitMs = retryDelay(response.headers, attempt);
    if (waitMs > 60_000) throw new Error('Server requested a retry in more than 60 seconds. Ledger: ' + ledger);
    await wait(waitMs);
  }
}

export async function summarize(logDir) {
  const directories = await readdir(logDir, { withFileTypes: true }).catch(error => {
    if (error.code === 'ENOENT') return [];
    throw error;
  });
  const tasks = new Map();
  for (const dir of directories.filter(entry => entry.isDirectory())) {
    const path = join(logDir, dir.name, 'usage.jsonl');
    const content = await readFile(path, 'utf8').catch(error => {
      if (error.code === 'ENOENT') return '';
      throw error;
    });
    const attempts = new Map();
    // An interrupted append can leave a partial final record.
    const completeLines = content.split('\n').slice(0, -1);
    for (const line of completeLines) {
      const record = JSON.parse(line);
      attempts.set(record.attempt, record);
    }
    for (const record of attempts.values()) {
      const task = tasks.get(record.task_id) ?? {
        task_id: record.task_id, attempts: 0, usage_missing: 0, unfinished: 0,
        known_tokens: Object.fromEntries(usageFields.map(field => [field, null])),
      };
      task.attempts++;
      if (record.event === 'started') task.unfinished++;
      if (count(record.usage?.total_tokens) === null) task.usage_missing++;
      for (const field of usageFields) {
        const value = count(record.usage?.[field]);
        if (value !== null) task.known_tokens[field] = (task.known_tokens[field] ?? 0) + value;
      }
      tasks.set(record.task_id, task);
    }
  }
  const summaries = Array.from(tasks.values());
  const knownTotals = Object.fromEntries(usageFields.map(field => {
    const values = summaries.map(task => task.known_tokens[field]).filter(value => value !== null);
    return [field, values.length ? values.reduce((sum, value) => sum + value, 0) : null];
  }));
  return {
    tasks: summaries,
    attempts: summaries.reduce((sum, task) => sum + task.attempts, 0),
    usage_missing: summaries.reduce((sum, task) => sum + task.usage_missing, 0),
    unfinished: summaries.reduce((sum, task) => sum + task.unfinished, 0),
    known_tokens: knownTotals,
  };
}

function positiveInteger(value, option, max = Number.MAX_SAFE_INTEGER) {
  const number = Number(value);
  if (count(number) === null || number < 1 || number > max) {
    throw new Error(option + ' must be a positive integer' + (max < Number.MAX_SAFE_INTEGER ? ' at most ' + max : ''));
  }
  return number;
}

export async function main(args) {
  const [command, ...options] = args;
  if (!command || command === '--help') {
    console.log('Usage: node Tools/Migration/assistant.mjs run --task ID --model MODEL --prompt FILE --max-output-tokens N [--attempts N] [--log-dir DIR]\n       node Tools/Migration/assistant.mjs summary [--log-dir DIR]');
    return;
  }
  if (command !== 'run' && command !== 'summary') throw new Error('Expected run or summary');
  const logOption = { 'log-dir': { type: 'string', default: defaultDir } };
  const runOptions = {
    task: { type: 'string' }, model: { type: 'string' }, prompt: { type: 'string' },
    'max-output-tokens': { type: 'string' }, attempts: { type: 'string', default: '1' },
  };
  const { values } = parseArgs({
    args: options,
    options: command === 'run' ? { ...logOption, ...runOptions } : logOption,
  });
  const logDir = resolve(values['log-dir']);
  if (command === 'summary') {
    console.log(JSON.stringify(await summarize(logDir), null, 2));
    return;
  }

  for (const name of ['task', 'model', 'prompt', 'max-output-tokens']) {
    if (!values[name]?.trim()) throw new Error('Required option: --' + name);
  }
  const maxOutputTokens = positiveInteger(values['max-output-tokens'], '--max-output-tokens');
  const attempts = positiveInteger(values.attempts, '--attempts', 5);
  const apiKey = process.env.OPENAI_API_KEY;
  if (!apiKey?.trim()) throw new Error('Set OPENAI_API_KEY in the environment');
  const prompt = (await readFile(values.prompt, 'utf8')).replace(/^\uFEFF/, '');
  if (!prompt.trim()) throw new Error('The prompt file is empty');
  const result = await runMigration({ taskId: values.task, model: values.model, prompt, apiKey, logDir, maxOutputTokens, attempts });
  console.log(JSON.stringify(result, null, 2));
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    await main(process.argv.slice(2));
  } catch (error) {
    console.error(error.message);
    process.exitCode = 1;
  }
}
