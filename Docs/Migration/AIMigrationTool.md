# AI 이식 CLI와 사용량 기록

Node.js 22 이상에서 동작한다. 별도 패키지 설치가 필요 없다. UE 5.8 이식 작업에 필요한 지시문, 확인된 Blueprint 동작, 입력·출력 사례를 UTF-8 텍스트 파일에 넣어 전달한다. 점수 이식 작업은 [5.7.4 기준값](./Baseline.md)에서 필요한 부분을 가져온다.

## 실행

PowerShell에서 작업 지시 파일을 준비하고, 셸 환경에 `OPENAI_API_KEY`를 설정한다. 모델과 응답당 출력 한도를 실행마다 지정한다.

```powershell
node Tools/Migration/assistant.mjs run --task score --model MODEL_ID --prompt Saved/score-prompt.md --max-output-tokens 2000
node Tools/Migration/assistant.mjs summary
```

`MODEL_ID`는 API 프로젝트에서 사용할 모델 ID로 바꾼다. `run`은 지정한 파일 내용을 [OpenAI Responses API](https://developers.openai.com/api/reference/resources/responses/methods/create)에 보내므로 호출 전에 지시 파일과 예상 비용을 확인한다. 출력 토큰 한도는 응답당 적용되며 입력 토큰이나 총비용의 상한으로 작동하지 않는다. 기본 요청 횟수는 1회다. `--attempts 2`처럼 명시하면 HTTP 408, 429 또는 5xx에 대해 추가 시도할 수 있다. 할당량 소진과 응답을 받기 전의 타임아웃·전송 오류는 자동 재시도하지 않는다.

실행 결과는 기본적으로 `Saved/MigrationAI/<run-id>/`에 저장된다. `--log-dir DIR`로 위치를 바꿀 수 있으며, 집계 시에도 같은 경로를 지정한다. 성공한 응답은 검토용 `draft.md`로 저장한다. UE 프로젝트 반영과 빌드는 별도로 진행한다.

## 토큰 집계

실행마다 `usage.jsonl`에 시작과 결과 이벤트를 쓴다. 작업 ID, 실행 ID, 모델, 시도 번호, 응답 식별자, 상태와 API가 돌려준 사용량을 기록한다. 입력·캐시 입력·출력·추론 출력·총 토큰을 집계하고, 사용량이 반환되지 않으면 `null`과 이유를 기록한다. API 키와 지시문은 사용량 로그에 쓰지 않는다.

`summary`는 여러 실행을 작업 ID별로 합산하고 전체 합계도 표시한다. `known_tokens`는 보고된 값의 합이며, `usage_missing`은 총 토큰을 알 수 없는 시도 수, `unfinished`는 결과 이벤트가 없는 시도 수다. 캐시 입력은 입력의 일부이며 추론 출력은 출력의 일부다.

## 검증

```powershell
node --test Tools/Migration/assistant.test.mjs
```

모의 HTTP 응답으로 성공, 429 재시도, 사용량 누락, 중단된 기록, 불완전 응답, 타임아웃과 할당량 소진을 확인했다. 실제 유료 API 호출은 실행하지 않아 실제 모델의 응답과 사용량은 이 단계에서 확인되지 않았다.

## 3단계 개발에 사용한 Codex 토큰

[응답별 실측 CSV](./Phase3TokenUsage.csv)는 구현부터 최종 보고까지의 Codex 기록을 담는다. 4단계 시작 후 종료된 3단계 세션을 다시 집계했다. 위 모의 테스트는 API 토큰을 소비하지 않았다.

| 구간 | 응답 수 | 입력 | 캐시 입력 | 출력 | 총 토큰 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 자동 승인 검토 | 1 | 144,693 | 135,680 | 110 | 144,803 |
| Codex | 9 | 1,747,074 | 1,724,800 | 7,424 | 1,754,498 |
| 합계 | 10 | 1,891,767 | 1,860,480 | 7,534 | 1,899,301 |
