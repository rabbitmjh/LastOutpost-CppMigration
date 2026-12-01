# Last Outpost Blueprint 이식 기준

- 기준 커밋: `d3fb1a948ab6a76bac75f92966153ee71ac0cf67`
- 엔진: 프로젝트 엔진 연동은 UE 5.7, 설치된 5.7의 패치 버전은 5.7.4로 확인.
- 원본: [UnrealBlueprintGame](https://github.com/rabbitmjh/UnrealBlueprintGame)
- 이식 작업 브랜치: `cpp-migration`
- 로컬 기준 태그 `blueprint-baseline`은 위 원본 커밋을 가리킨다.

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

UE 5.7.4 (CL 51494982)의 Blueprint 컴파일 출력에서 `BP_Character.SaveResult`는 소총, 권총, 샷건별로 `CurrentClip + MaxClip`을 계산해 GameInstance에 저장한다. `WBP_WinEndMap`은 GameInstance의 잔여 자원에 아래 가중치를 곱한 뒤 정수 항목 점수 다섯 개를 합산해 `ScoreSumText`에 표시한다.

| 입력 순서 | 자원 | 단위당 점수 |
| ---: | --- | ---: |
| 1 | 소총 잔탄 | 2 |
| 2 | 권총 잔탄 | 3 |
| 3 | 샷건 잔탄 | 6 |
| 4 | 수류탄 잔량 | 300 |
| 5 | 공습 잔량 | 1,000 |

### 점수 위젯 PIE 실측

`StartMap`에서 PIE를 시작하고 GameInstance의 다섯 필드에 표의 값을 설정한 뒤 실제 `WinEndMap`을 열었다. 매번 새로 생성된 원본 위젯에서 `ScoreSum`과 표시 문자열을 읽었다. 입력 순서는 위 가중치 표와 같다.

| 잔여 자원 입력 | 항목별 점수 | 합계 | 표시 문자열 |
| --- | --- | ---: | --- |
| 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0 | 0 | 0점 |
| 1, 0, 0, 0, 0 | 2, 0, 0, 0, 0 | 2 | 2점 |
| 0, 1, 0, 0, 0 | 0, 3, 0, 0, 0 | 3 | 3점 |
| 0, 0, 1, 0, 0 | 0, 0, 6, 0, 0 | 6 | 6점 |
| 0, 0, 0, 1, 0 | 0, 0, 0, 300, 0 | 300 | 300점 |
| 0, 0, 0, 0, 1 | 0, 0, 0, 0, 1000 | 1000 | 1000점 |
| 301, 95, 33, 2, 1 | 602, 285, 198, 600, 1000 | 2685 | 2685점 |
| 350, 135, 48, 3, 2 | 700, 405, 288, 900, 2000 | 4293 | 4293점 |

## UE 5.7.4 실행 비교표

| ID | 재현 조건 | 기록할 값 | 5.7.4 실측 |
| --- | --- | --- | --- |
| SCORE-01-A | 결과 화면을 여는 기준 플레이 1회 | 잔여 탄약·수류탄·공습과 최종 점수 | 다섯 웨이브 완료 후 `350, 135, 48, 3, 2` → `4293점` |
| SCORE-01-B | 기준 승리 시나리오에서 소총 잔탄만 변경 | 같은 입력 항목과 최종 점수 | `301, 135, 48, 3, 2` → `4195점` |
| SCORE-01-C | 기준 승리 시나리오에서 잔여 자원 다섯 종류 변경 | 같은 입력 항목과 최종 점수 | `301, 95, 33, 2, 1` → `2685점` |
| WAVE-01-A | 새 게임 시작 후 마지막 웨이브까지 완료 | 웨이브 번호, 스폰·종료 조건, 승리 화면 | 1~5 웨이브, 총 121개체 활성화. 마지막 처치 후 내부 번호 6을 거쳐 `WinEndMap` 진입. |
| WAVE-01-B | 웨이브 중 패배 후 다시 시작 | 패배 화면, 새 게임의 초기 웨이브 | 첫 웨이브에서 사망 후 `LostEndMap` 진입. 시작 메뉴를 거쳐 재시작 직후 내부 초기값 0과 첫 웨이브의 몬스터 활성화 확인. |
| POOL-01-A | 같은 몬스터를 반환 후 다시 활성화 | 개체 식별자, 활성 여부, 체력, 충돌과 AI 상태 | 초기 풀 60개체. 동일 액터 이름으로 재활성화한 개체 32개 확인. |

### 웨이브 및 몬스터 풀 PIE 실측

`StartMap`의 시작 버튼으로 게임 맵을 열었다. 승리 시나리오는 플레이어 피해를 끄고 게임 시간을 5배로 설정한 뒤, 웨이브별 스폰이 끝나면 원본 피해 이벤트로 몬스터를 처치했다. SCORE-01-B/C는 첫 웨이브에서 해당 무기의 `MaxClip` 또는 플레이어의 잔량 필드를 조정한 뒤 원본 `SaveResult`와 `WinEndMap`을 거쳐 점수를 확인했다. 패배 시나리오는 첫 적의 활성화를 확인한 뒤 기본 피해 설정의 플레이어에게 치명 피해를 적용했다.

| 웨이브 | 스켈레톤 | 드래고노이드 | 무장 드래고노이드 | 합계 |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 8 | 0 | 0 | 8 |
| 2 | 10 | 4 | 0 | 14 |
| 3 | 12 | 8 | 2 | 22 |
| 4 | 14 | 12 | 6 | 32 |
| 5 | 18 | 16 | 11 | 45 |
| 합계 | 62 | 40 | 19 | 121 |

첫 웨이브 시작 시 종류별로 20개체가 이미 존재했다. 활성화는 액터 충돌이 꺼졌다 켜지는 전환으로 집계했다. 동일한 `BP_Skeleton_C_0`은 1웨이브에서 풀로 반환된 뒤 체력 0, 숨김, 충돌·Tick·AI 정지 상태였다. 2웨이브에 체력 15, 표시, 충돌·Tick·AI 활성 상태로 재사용됐다. 드래고노이드와 무장 드래고노이드에서 관측한 재활성화 체력은 각각 20과 25였다.

## AI 사용량

이 단계는 Codex로 조사와 기준 문서를 작성했다. 이 대화의 호출별 토큰은 미측정이다. 이후 이식 도구의 API 응답에서 작업 ID, 모델, 시도 번호, 입력·출력·총 토큰을 기록한다. 사용량이 반환되지 않으면 `null`로 기록한다.
