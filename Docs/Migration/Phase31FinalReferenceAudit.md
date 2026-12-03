# 31단계 최종 참조 감사

기존 Win64 Cook 목록을 시드로 삼아 UE 5.8에서 현재 에셋을 다시 열었다. 감사 범위는 시드의 의존성을 포함한 패키지 1,254개다. 엔진이 해석한 함수의 실제 소유 클래스와 멤버 이름, 생성 델리게이트의 함수 이름, 연결되지 않은 이름 핀과 함수 이름 문자열을 기록했다.

| 항목 | 결과 |
|---|---:|
| 프로젝트 EventGraph | 53개 |
| 노드가 남은 프로젝트 EventGraph | 7개 |
| 남은 프로젝트 EventGraph 노드 | 67개 |
| 해석 불가 프로젝트 EventGraph 함수 호출 | 0개 |
| 23단계 기준과 일치한 AnimBP 보호 노드 | 364개 |

EventGraph 노드 수에서 외부 에셋과 Animation Modifier를 제외했다. 30단계 직후 기록과 그래프 노드·연결·바인딩을 비교했다. 26단계 전 기록을 기준으로 AnimGraph와 전환·상태 머신의 노드 및 연결, 현재 감사 범위의 Notify도 대조했다.

설계 도구인 FootstepEffectTagModifier의 AddEffectNotifyAndSetParams 함수에 SetParameters 미해석 호출 1개가 남아 있다. 이 감사의 프로젝트 런타임 EventGraph에는 해당 호출이 없다. 프로젝트 에셋은 읽기 전용으로 감사했다.

런타임 목록 밖의 직접 참조 패키지 7개를 추가한 감사에서는 의존성을 포함해 총 1,305개 패키지를 검사했다. 30단계에서 남긴 세 이름은 다음과 같이 구분된다.

| 이름 | 감사에서 확인한 참조 |
|---|---|
| ResetCanAttack | BP_MonsterBase의 Attack 그래프가 해당 이름으로 델리게이트를 생성한다. |
| StopMovement | BP_MonsterBase의 Attack 그래프 호출은 Engine.Controller의 함수로 해석된다. 검사 범위에서 BP 사용자 이벤트를 직접 호출하는 노드는 발견되지 않았다. |
| shootBullet | BP_BaseWeapon의 shootBullet 함수 안에 K2_SetTimer의 함수 이름 문자열로 남아 있다. BP_Character의 동명 이벤트를 직접 가리키는 호출은 발견되지 않았다. |

직접 참조를 추가한 감사에서도 미해석 함수 호출은 같은 Modifier의 1건이었다. 동명 이벤트 2개는 이번 감사에서 저장 삭제하지 않았다.

32단계 Win64 Shipping 패키지에서는 IMC_MouseLook이 새 IoStore에 포함되는지를 확인해야 한다. 기존 Cook 목록은 현재 빌드의 배포 검증 결과로 사용할 수 없다.

## 재현

```powershell
Copy-Item Saved/blueprint_audit.tsv Saved/phase31_before.tsv
& Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt -Phase31
& Tools/Migration/Phase31/VerifyPhase31.ps1
```

비교에는 26단계 작업 전 Saved/phase26_before.tsv와 변경 전후 그래프 증거가 필요하다.

[토큰 기록](Phase31TokenUsage.csv)
