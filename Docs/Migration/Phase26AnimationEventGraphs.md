# 26단계 Animation Blueprint EventGraph 정리

실행 범위는 애니메이션 블루프린트 8개의 EventGraph다. 플레이어 자세, 수류탄 투척과 사망, 드론 사격, 몬스터 공격과 사망은 기존 C++ UOutpostCombatAnimInstance 경로를 사용한다. 무기 AnimBP 3개에서는 미연결 업데이트 이벤트와 Pawn 조회 노드를 제거했다.

| 애니메이션 블루프린트 | 삭제 전 | 삭제 후 |
|---|---:|---:|
| ABP_Drone | 24 | 0 |
| ABP_Dragonide | 20 | 0 |
| ABP_Skeleton | 15 | 0 |
| ABP_PlayerCharacter | 79 | 0 |
| ABP_Unarmed_Player | 64 | 0 |
| AB_M4A1 | 2 | 0 |
| ABP_Weap_Pistol | 2 | 0 |
| ABP_Weap_Shotgun | 2 | 0 |
| 합계 | 208 | 0 |

UE 5.8에서 저장 없이 컴파일한 계획과 저장 직전 계획을 비교하고, 원본 8개의 SHA-256이 일치하는 백업을 생성한 뒤 저장했다. 저장 로그는 오류 0건이며 기존 발소리 GameplayTag와 BTService 미연결 실행 핀 관련 경고가 있었다.

저장 후 감사에서 AnimGraph, 상태 머신, 전환, IK, Notify와 대상 외 그래프의 노드 및 연결이 일치했다. 전체 감사 로그는 오류 0건과 기존 경고 4건을 기록했다.

헤드리스 PIE에서 수류탄 투척, 사격·재장전, 조준점·엄폐, 두 가지 5웨이브 시나리오와 패배 후 재시작을 검증했다. 몬스터 3종의 공격 피해 5·10·15와 사망 후 풀 재사용, 드론 추적·사격·범위 이탈도 통과했다. 실제 화면과 오디오 청취 검증은 32단계에 포함된다.

- 에셋별 결과는 [Phase26Results.csv](Phase26Results.csv)
- 커밋 전 세션 로그에서 집계한 토큰 사용량은 [Phase26TokenUsage.csv](Phase26TokenUsage.csv)

## 검증 재현

프로젝트 루트에서 아래 명령을 실행한다. 그래프 비교에는 저장 전에 생성한 Saved/phase26_before.tsv와 Saved/phase26_plan.tsv가 필요하다.

```powershell
& Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt
& Tools/Migration/EventGraphBatch/Verify-EventGraphBatch.ps1 -Phase26
& Tools/Migration/Phase26/Verify-Phase26Runtime.ps1
```
