# BP_Character EventGraph 정리

25단계에서 Enhanced Input의 옛 진입 노드를 제거한 뒤에도 기존 함수와 연결된 값 노드, 실행 연결이 끊긴 분기, 주석이 EventGraph에 남아 있었다. 이번 변경은 `BP_Character`의 EventGraph만 정리한다.

메모리 검사와 저장 전에 `BP_Character` 역참조 패키지를 로드했다. 여기에는 무장·무장 해제 AnimBP와 Shipping 밖의 M4A1 컨트롤러·게임 모드·HUD가 포함된다. 같은 Blueprint의 다른 그래프도 검사했다. 다른 그래프에서 옛 커스텀 이벤트를 이름으로 참조하면 해당 이벤트와 연결된 노드 묶음을 유지한다. 검토 중 알 수 없는 이벤트·입력 진입점이나 현재 핀이 연결된 수명 주기 이벤트도 유지한다.

UE 5.8 메모리 컴파일에서 524개 노드가 55개로 줄었다. 469개는 기존 입력·Tick 하위 분기와 그에 연결된 계산·호출·주석 등을 포함한다. 참조가 확인된 이벤트 10개와 그 연결 묶음은 남겼다. 예를 들어 `SpawnGrenade`에는 AnimBP EventGraph의 정적 참조가 있고, `PickupWeapon_event`에는 플레이어의 다른 함수 그래프에서 참조가 남아 있다. AnimGraph, 플레이어의 함수 그래프, 변수, 컴포넌트 기본값은 제거 범위에 포함하지 않았다.

## 검증 결과

저장 후 헤드리스 PIE에서 카메라·앉기·역전, 무기 슬롯·재장전, 수류탄·공습을 확인했다. 일반·즉시 처치 두 흐름의 다섯 웨이브와 승리·패배·재시작이 통과했다. 최종 감사에서 EventGraph 노드 55개, 연결된 실행 진입점 9개, 애니메이션 보존 목록 364개를 확인했다. 신규 Shipping 패키징은 이번 변경의 검증 범위에 포함하지 않았다.
## 재현

정리 이전 체크아웃에서 실행한다.

```powershell
./Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt -CommandletSource Tools/Migration/PlayerEventGraph -Mode DryRun
./Tools/Migration/PlayerEventGraph/Invoke-PlayerEventGraphCleanup.ps1
./Tools/Migration/Phase18/Invoke-Phase18.ps1 -Mode Verify
./Tools/Migration/Phase24/Verify-Phase24Wave.ps1
./Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt
./Tools/Migration/Phase25/Verify-Phase25.ps1
```

[토큰 기록](PlayerEventGraphTokenUsage.csv)은 커밋 준비 시점까지 집계했다.
