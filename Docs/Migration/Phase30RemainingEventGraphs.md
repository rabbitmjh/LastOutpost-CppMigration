# 30단계 남은 EventGraph 참조 정리

| 블루프린트 | 삭제 전 | 삭제 후 |
|---|---:|---:|
| BP_Drone | 10 | 0 |
| BP_MonsterBase | 26 | 25 |
| BP_Character | 55 | 25 |
| WBP_UI | 41 | 0 |
| BP_BaseWeapon | 14 | 2 |
| WBP_HPBar | 9 | 9 |
| 합계 | 155 | 61 |

감사에서 직접 참조한 패키지의 Blueprint 함수, 이벤트, 델리게이트, 이름 핀, 위젯 바인딩을 확인했다. 남아 있는 시작점과 다른 그래프에서 참조하는 사용자 이벤트에서 도달할 수 있는 노드를 유지했다. 연결이 끊긴 가지를 제거하기 전에 대상 에셋 5개를 원본과 SHA-256이 일치하는 백업으로 저장했다. 드론의 기존 테스트 호출은 제거된 BP 이벤트에서 C++의 AttackNativeTarget으로 옮겼다.

무기 자식 BP의 부모 BeginPlay 호출, 외부 에셋, 애니메이션 제작용 Modifier는 범위에 포함하지 않았다. 드론 사격과 수류탄 투척 Notify는 기존 네이티브 AnimNotify 핸들러가 처리한다.

## 남은 엔트리

| 에셋 | 이벤트 | 유지 근거 |
|---|---|---|
| BP_Character | dropWeapon_event, PickupWeapon_event, UnsetGrenade | DropDuplicatedWeapons, initializePlayer, SelectWeapon에서 호출 |
| BP_Character | shootBullet | 동일 이름의 무기 함수와 구분이 필요한 참조를 보수적으로 유지 |
| BP_MonsterBase | Die | TakeDamage와 Skeleton·Dragonide의 Die 그래프에서 참조 |
| BP_MonsterBase | ResetCanAttack, StopMovement | 타이머·이름 참조 검사에서 유지한 경로. StopMovement는 엔진 컨트롤러의 동명 호출도 있어 별도 해석이 필요 |
| WBP_HPBar | SetHPBar, Setparent | 몬스터 초기화·피해·활성화 함수에서 참조 |
| BP_BaseWeapon | playShootingMontage | BP_BaseWeapon의 shootBullet 함수에서 호출 |
| 무기 자식 BP 3개 | BeginPlay | 29단계에서 남긴 부모 BeginPlay 호출 |

저장 후 감사에서 다른 그래프의 노드와 연결, 애니메이션 Notify가 일치했다. 감사 오류는 0건이었다.

오프스크린 PIE에서 메뉴·도움말·HUD 갱신·4,293점 표시·승패 메뉴 복귀를 확인했다. 플레이어 입력, 두 가지 5웨이브 시나리오, 패배 후 재시작, 조준점과 엄폐도 통과했다. 기존 몬스터 프로브는 수정 전후 비교에서 표적 획득 전에 공격을 시도했다. 최종 확인은 표적 획득 뒤 네이티브 공격을 호출해 몬스터 3종의 피해 5·10·15와 사망 후 풀 재사용을 검증했다. 드론 추적·범위 진입 및 이탈·사격 피해도 통과했다.

- 에셋별 결과는 [Phase30Results.csv](Phase30Results.csv)
- 커밋 전 토큰 사용량은 [Phase30TokenUsage.csv](Phase30TokenUsage.csv)

## 재검증

```powershell
& Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt
& Tools/Migration/EventGraphBatch/Verify-EventGraphBatch.ps1 -Phase30
& Tools/Migration/Phase28/VerifyPhase28Runtime.ps1 -UIOnly
& Tools/Migration/Phase26/Verify-Phase26Runtime.ps1 -Phase 30
```

그래프 비교에는 작업 전 Saved/phase30_before.tsv와 Saved/phase30_plan.tsv가 필요하다.
