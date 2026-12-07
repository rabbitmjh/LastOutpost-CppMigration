# 승리 점수 C++ 이식

UE 5.8.3 (CL 58210709)에서 `UOutpostScoreLibrary::CalculateVictoryScore`를 구현했다. `WBP_WinEndMap`은 기존 GameInstance의 잔여 탄약·수류탄·공습을 읽고 C++ 함수 한 번으로 항목별 점수와 합계를 얻는다. 위젯의 점수 문자열, 표시 순서, 버튼 동작은 기존 경로를 사용한다. `BP_WaveManager.SaveResult`의 잔여 자원 저장 방식도 유지했다.

## 5.7.4 기준값 대조

UE 5.8.3 헤드리스 PIE에서 C++ 직접 호출값과 원본 승리 위젯의 항목 점수, 합계 및 표시 문자열을 [Blueprint 기준값](./Baseline.md)과 각각 비교했다. 입력 순서는 소총, 권총, 샷건, 수류탄, 공습이다.

| 잔여 자원 | 승리 위젯 표시 | 검증 경로 |
| --- | ---: | --- |
| 350, 135, 48, 3, 2 | 4293점 | StartMap → GameMap → 5개 웨이브 완료 → WinEndMap |
| 0, 0, 0, 0, 0 | 0점 | GameInstance 입력 후 WinEndMap |
| 1, 0, 0, 0, 0 | 2점 | GameInstance 입력 후 WinEndMap |
| 0, 1, 0, 0, 0 | 3점 | GameInstance 입력 후 WinEndMap |
| 0, 0, 1, 0, 0 | 6점 | GameInstance 입력 후 WinEndMap |
| 0, 0, 0, 1, 0 | 300점 | GameInstance 입력 후 WinEndMap |
| 0, 0, 0, 0, 1 | 1000점 | GameInstance 입력 후 WinEndMap |
| 301, 95, 33, 2, 1 | 2685점 | GameInstance 입력 후 WinEndMap |
| 301, 135, 48, 3, 2 | 4195점 | GameInstance 입력 후 WinEndMap |

전체 승리 흐름에서 5개 웨이브, 총 121개체 활성화, 동일 액터 32개체 재사용도 기준과 일치했다. 첫 웨이브에서 패배 후 `LostEndMap`, 시작 메뉴, `GameMap` 순으로 진입했다. 승리 경로에서는 웨이브마다 원본 피해 이벤트로 몬스터를 처치했다.

UE 5.8.3의 Win64 Development Editor 및 Win64 Shipping 타깃이 빌드됐다. 실행 검증은 에디터 내 플레이에서 수행했다.

이 작업은 Codex로 수행했다. 외부 이식 API 환경에 키가 없어 유료 API 호출은 실행하지 않았다.

## AI 사용량

[응답별 실측 CSV](./Phase4TokenUsage.csv)는 이식부터 최종 보고까지의 Codex 및 자동 승인 검토 기록이다. 5단계에서 종료된 4단계 세션 로그를 다시 집계했다.

| 구간 | 응답 수 | 입력 | 캐시 입력 | 출력 | 총 토큰 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 자동 승인 검토 | 5 | 803,101 | 775,296 | 659 | 803,760 |
| Codex | 38 | 8,090,403 | 8,059,136 | 12,832 | 8,103,235 |
| 합계 | 43 | 8,893,504 | 8,834,432 | 13,491 | 8,906,995 |
