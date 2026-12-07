# 24단계 — 앉기 Timeline과 옛 사망 델리게이트 정리

## 이식

- `BP_Character`의 `crouch`와 `stand` Timeline에서 두 키와 보간 데이터를 독립 `CurveFloat` 자산으로 복사했다. 길이는 각각 0.3초다. C++이 생성한 타임라인 컴포넌트에서 54 → 10, 10 → 54의 스프링암 높이를 재생한다. 도중에 반대 입력이 들어오면 현재 높이부터 새 곡선을 재생한다.
- `BP_MonsterBase`와 `BP_WaveManager`를 참조하는 패키지의 그래프를 확인했다. `MainMap`에는 레벨 스크립트가 없고, 발견된 바인딩 두 개는 `BP_WaveManager`의 이전 웨이브 처리에 있었다. 현재 웨이브 매니저가 구독하는 `NativeDied`만 C++에서 방송한다.
- `BP_Character`의 Timeline 노드 2개, `BP_MonsterBase`의 방송 노드와 델리게이트 시그니처, `BP_WaveManager`의 바인딩·해제 노드 2개가 이번 정리 범위다. 각 에셋을 저장 전 백업하고 SHA-256을 확인한다.

## 재현

```powershell
./Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt -CommandletSource Tools/Migration/Phase24 -Mode DryRun
./Tools/Migration/Phase24/Invoke-Phase24.ps1 -Mode InstallCurves
./Tools/Migration/Phase18/Invoke-Phase18.ps1 -Mode Verify
./Tools/Migration/Phase24/Invoke-Phase24.ps1 -Mode DryRemove
./Tools/Migration/Phase24/Invoke-Phase24.ps1 -Mode Remove
./Tools/Migration/Phase18/Invoke-Phase18.ps1 -Mode Verify
./Tools/Migration/Phase24/Verify-Phase24Wave.ps1
./Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt
```

## 검증

- 제거 전후 헤드리스 PIE에서 초기 높이 54, 앉기 10, 일어서기 54를 확인했다. 앉는 중 35.67 높이에서 반대 입력을 넣어 높이가 유지된 채 54로 돌아오는 것을 확인했다.
- 일반 처치와 스폰 직후 처치 모두 웨이브별 8·14·22·32·45개체를 기록했다. 두 실행은 몬스터 풀 재사용, 승리, 패배와 재시작의 첫 스폰까지 통과했다.
- 제거 명령은 3개 Blueprint를 재컴파일하고 검증된 6개 노드만 저장했다. 22단계 Shipping 패키지는 검증 기준으로 사용했다. 24단계의 새 Shipping 패키징은 이후 정리 단계에서 진행한다.
최종 UE 5.8 명령줄 재감사에서 대상 노드 6개가 사라지고 애니메이션 보존 목록 364개가 일치했다. 애니메이션 에셋 파일의 Git 변경은 없다.

## 이후 정리 범위

23단계 목록의 기타 실행 노드는 개별 참조 확인 뒤 정리한다. 특히 `UBTDecorator_BlueprintBase`는 Blueprint 조건 함수의 구현 존재 여부를 초기화에서 읽으므로, C++ 조건 판정이 있다는 사실을 근거로 옛 조건 그래프를 삭제하기 전에 관찰·중단 동작을 검증한다. AnimGraph와 관련 에셋은 보존한다.

[24단계 토큰 기록](Phase24TokenUsage.csv)은 커밋 준비 시점까지의 응답을 포함한다.
