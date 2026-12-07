# 35단계 잔여 EventGraph 정리

대상은 31단계 감사에서 동명 호출 때문에 남겨 둔 두 이벤트다. BP_MonsterBase의 Attack 그래프에 있는 StopMovement 호출은 Engine.Controller의 함수였다. BP_BaseWeapon의 타이머는 수신자 핀이 비어 있고 기본 수신자가 self여서 BP_Character의 shootBullet 이벤트를 호출하지 않았다. 직접 참조 패키지의 그래프와 델리게이트, 이름 핀, 위젯 바인딩까지 다시 검사했다.

| 에셋 | 제거한 이벤트 | 삭제 전 | 삭제 후 |
|---|---|---:|---:|
| BP_MonsterBase | StopMovement | 25 | 22 |
| BP_Character | shootBullet | 25 | 23 |

원본 두 개를 백업하고 SHA-256으로 대조한 뒤 검토한 5개 노드를 제거했다. 두 EventGraph에 남은 노드 ID와 연결을 삭제 전 기록과 대조했다.

| 남은 범위 | 노드 | 유지 근거 |
|---|---:|---|
| BP_MonsterBase | 22 | Attack의 ResetCanAttack 델리게이트와 피해·몬스터 자식 그래프에서 쓰는 Die 경로 |
| BP_Character | 23 | 무기 버리기·줍기 및 수류탄 해제 이벤트를 호출하는 기존 함수 |
| WBP_HPBar | 9 | 몬스터 초기화·피해·활성화 함수가 호출하는 체력바 이벤트 |
| BP_BaseWeapon | 2 | shootBullet 함수에서 호출하는 사격 몽타주 이벤트 |
| 무기 자식 BP 3개 | 6 | BeginPlay 및 부모 호출 |
| 합계 | 62 | 7개 EventGraph |

삭제 후 UE 감사에서 프로젝트 EventGraph의 미해석 함수 호출은 0건이었다. AnimGraph 보호 대상 364개와 다른 그래프 및 Notify가 일치했다. 수류탄은 약 46.6cm 상승했고 미리보기 표식과 첫 충돌점의 차이는 5.0cm였다. 사격·재장전·조준점·엄폐, 두 가지 5웨이브와 패배 후 재시작, 몬스터 3종 공격·풀 재사용과 드론 사격도 통과했다. 35단계에서 새 Shipping 패키지는 생성하지 않았다.

## 재검증

```powershell
& Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase33_cooked.txt -Phase31
& Tools/Migration/EventGraphBatch/Verify-EventGraphBatch.ps1 -Phase35
& Tools/Migration/Phase24/Verify-Phase24Inventory.ps1
& Tools/Migration/Phase33/VerifyGrenade.ps1
& Tools/Migration/Phase26/Verify-Phase26Runtime.ps1 -Phase 35
```

그래프 비교에는 Saved/phase35_before.tsv와 Saved/phase35_plan.tsv가 필요하다.

[에셋별 결과](Phase35Results.csv) · [저장된 승인 검토 토큰 기록](Phase35TokenUsage.csv)

35단계의 본 작업 응답별 토큰 기록은 집계 시점의 로컬 로그에서 확인할 수 없었다. CSV는 확인된 승인 검토 기록이다.
