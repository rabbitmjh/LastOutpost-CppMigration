# Last Outpost Blueprint 이식 기준

- 기준 커밋: `d3fb1a948ab6a76bac75f92966153ee71ac0cf67`
- 엔진: 프로젝트 엔진 연동은 UE 5.7, 설치된 5.7의 패치 버전은 5.7.4로 확인.
- 원본: [UnrealBlueprintGame](https://github.com/rabbitmjh/UnrealBlueprintGame)
- 이식 작업 브랜치: `cpp-migration`

## 확인한 연결 지점

| 대상 | 확인한 파일 또는 에셋 |
| --- | --- |
| 시작 맵 | `/Game/Maps/StartMap` |
| 기본 GameMode | `/Game/Framework/GM_MyGameMode` |
| GameInstance | `/Game/Framework/GI_LastOutpostGameInstance` |
| 이식 조사 대상 | `BP_WaveManager`, `BP_MonsterPool`, `WBP_WinEndMap` |

위 항목은 프로젝트 설정과 에셋 목록에서 확인했다.

### 점수 입력과 결과 화면

원본 에셋의 직렬화된 이름을 읽어 다음 조사 지점을 확인했다.

| 에셋 | 확인한 심볼 |
| --- | --- |
| `/Game/Framework/GI_LastOutpostGameInstance` | `ResultAssaultAmmo`, `ResultPistolAmmo`, `ResultShotgunAmmo`, `ResultGrenadeCount`, `ResultAirStrikeCount` |
| `/Game/Blueprints/UI/WinEndMap/WBP_WinEndMap` | 동일한 다섯 입력 이름, `ScoreAssult`, `ScorePistol`, `ScoreShotgun`, `ScoreGrenade`, `ScoreAirStrike`, `ScoreSum`, `ScoreSumText` |
| `/Game/Maps/WinEndMap` | `WBP_WinEndMap` 참조 |
| `/Game/Maps/GameMap` | `BP_WaveManager`, `BP_MonsterPool` 참조 |

점수 실측은 소총·권총·샷건 잔탄을 각각 기록하고, 수류탄과 공습 잔량 및 표시된 합계를 함께 기록한다. 이름과 참조는 계산식, 실행 순서 또는 동작의 증거가 아니므로 점수 공식과 수치는 UE 5.7.4 에디터 및 실행에서 별도로 검증한다.

## UE 5.7.4 실행 비교표

| ID | 재현 조건 | 기록할 값 | 5.7.4 실측 |
| --- | --- | --- | --- |
| SCORE-01-A | 결과 화면을 여는 기준 플레이 1회 | 잔여 탄약·수류탄·공습과 최종 점수 | 미측정 |
| SCORE-01-B | 가능한 경우 기준과 같은 승패 조건에서 한 종류의 잔여 자원만 변경 | 같은 입력 항목과 최종 점수 | 미측정 |
| SCORE-01-C | 가능한 경우 여러 잔여 자원을 변경 | 같은 입력 항목과 최종 점수 | 미측정 |
| WAVE-01-A | 새 게임 시작 후 마지막 웨이브까지 완료 | 웨이브 번호, 스폰·종료 조건, 승리 화면 | 미측정 |
| WAVE-01-B | 웨이브 중 패배 후 다시 시작 | 패배 화면, 새 게임의 초기 웨이브 | 미측정 |
| POOL-01-A | 같은 몬스터를 반환 후 다시 활성화 | 개체 식별자, 활성 여부, 체력, 충돌과 AI 상태 | 미측정 |

입력값과 결과를 같은 실행에서 기록한다. 랜덤 요소가 영향을 주는 경우 비교 조건과 관측 로그를 함께 남긴다.

## AI 사용량

이 단계는 Codex로 조사와 기준 문서를 작성했다. 이 대화의 호출별 토큰은 미측정이다. 이후 이식 도구의 API 응답에서 작업 ID, 모델, 시도 번호, 입력·출력·총 토큰을 기록한다. 사용량이 반환되지 않으면 `null`로 기록한다.
