# 다른 Blueprint의 EventGraph 정리

기존 Shipping 패키지 목록에서 `BP_Character`, 외부 에셋과 에디터용 애니메이션 Modifier를 제외한 EventGraph 52개를 메모리에서 검토했다. 호출 가능한 이벤트, 독립 실행 진입점, 입력·타임라인, 다른 그래프의 참조와 그에 연결된 노드를 보존했다. 49개 에셋에서 1,306개 노드를 제거한 상태의 메모리 컴파일이 성공했다. [전체 메모리 검사 목록](EventGraphBatchDryRun.csv)은 저장 여부와 별도로 각 에셋의 전후 값을 담는다.

자동 승인 검토는 AnimBP·AI·UI·레벨까지 함께 저장하는 작업을 변경 범위가 넓다는 이유로 거부했다. 저장 범위를 아래 네 개의 게임플레이 Blueprint로 좁혔다. 저장 전에 각 원본의 SHA-256 백업과 메모리 계획 일치를 확인한다.

| Blueprint | 이전 | 이후 |
| --- | ---: | ---: |
| BP_BaseWeapon | 175 | 14 |
| BP_WaveManager | 106 | 0 |
| BP_Grenade | 45 | 0 |
| BP_AirStrike | 54 | 0 |

웨이브의 `SpawnOneMonster`와 마지막으로 남아 있던 옛 `CreateDelegate`·타이머 분기를 함께 제거했다. 무기의 기존 공개 이벤트 중 다른 그래프와 결합한 경로는 보존했다. AnimGraph, BT 조건 그래프, 맵과 UI는 이번 저장 범위에 포함하지 않는다.

## 검증

헤드리스 PIE에서 앉기, 무기 전환, 사격·재장전, 수류탄과 공습 조준을 확인했다. 일반·즉시 처치 두 흐름에서 5개 웨이브, 승리·패배 및 재시작을 통과했다. 조준점 표적 피해 5와 총구 앞 엄폐 시 피해 이전을 재검증했다.

저장된 네 EventGraph를 재감사하고 나머지 그래프의 노드와 연결 및 애니메이션 노티파이를 기존 감사와 대조했다. [저장 결과](EventGraphBatchResults.csv)에 에셋별 확인 수치를 기록했다. 피스톨·라이플·샷건의 기존 부모 BeginPlay 노드는 빈 Blueprint 오버라이드가 제거되면서 AActor의 ReceiveBeginPlay로 해석된다. 세 자식 에셋의 노드와 핀 및 파일 내용은 유지됐고, PIE에서 세 무기의 선택·사격 경로를 확인했다. 재감사는 오류 0건, 경고 4건이었다. 새 Shipping 패키지는 만들지 않았다.
## 재현

```powershell
./Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt -CommandletSource Tools/Migration/EventGraphBatch -Mode DryRun
./Tools/Migration/EventGraphBatch/Invoke-EventGraphBatch.ps1
./Tools/Migration/Phase25/Verify-Phase25Runtime.ps1
./Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt
./Tools/Migration/EventGraphBatch/Verify-EventGraphBatch.ps1
```

[토큰 기록](EventGraphBatchTokenUsage.csv)은 커밋 준비 시점까지 집계한다.
