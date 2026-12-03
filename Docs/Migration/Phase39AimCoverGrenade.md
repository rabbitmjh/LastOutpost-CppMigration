# 39단계 견착 연사·엄폐 판정·수류탄 미리보기

## 견착 연사

캐릭터 포즈 갱신 뒤와 사격 직전에 무기 조준축을 시점에 다시 맞춘다. PIE에서 소총·권총·샷건의 견착 첫 발이 화면 중앙 표적에 명중했다. 최대 600 cm/s의 옆 이동과 초당 80도 회전을 입력하며 소총을 9발 연사했을 때 화면과 조준축의 최대 편차는 1.83도였다.

## 벽 모서리

견착 중 카메라와 총구 사이를 검사한다. 무기 메시가 벽을 통과한 상태에서도 해당 벽에서 탄환을 처리하고 기존 충돌 효과와 반동을 적용한다. 조준점에서 표적이 보이고 총구 뒤쪽만 가려지는 배치에서 엄폐물 피해는 5, 뒤쪽 표적 피해는 0이었다.

## 수류탄 미리보기

투척 조준 중 첫 충돌까지의 예상 비행 경로를 청록색 점으로 표시한다. 첫 충돌 위치의 기존 바닥 표식에 큰 주황색 점을 추가한다. 점 표시는 투척 시 해제된다. PIE에서 표식과 실제 첫 충돌의 거리는 5.00 cm였으며, 비행 약 2.51초와 인벤토리 1개 소모를 확인했다.

```powershell
& Tools/Migration/Phase38/VerifyAim.ps1 -Phase39
& Tools/Migration/Phase33/VerifyGrenade.ps1 -Phase39
& Tools/Migration/Phase25/Verify-Phase25Runtime.ps1 -ReticleOnly
& Tools/Migration/Phase22/BuildShipping.ps1 -Phase 39
& Tools/Migration/Phase22/VerifyPackagedFlow.ps1 -Phase 39
```

자동 검증은 입력과 충돌 수치, 미리보기 컴포넌트의 표시 상태를 검사했다. 오프스크린 캡처 `Saved/Phase39GrenadePreview.png`에서 청록색 궤적과 주황색 첫 충돌점을 확인했다. 수동 조작 체감은 별도로 확인하지 않았다.

Win64 Shipping 실행 파일은 `Packaging/LastOutpost-Cpp-Win64-Phase39-20261204-010307/Windows/DefenceSurvival.exe`다. 네 맵의 실행 검증을 통과했다. 같은 IoStore로 실행한 Shipping 계측에서도 견착 소총 조준축 0.000도, 마우스 입력, 5웨이브, 승패 후 재시작 및 수류탄 투척 검증을 통과했다.

[확인 가능한 토큰 기록](Phase39TokenUsage.csv)

CSV에는 현재 집계 가능한 승인 검토 기록을 담았다. 본 작업의 응답별 토큰은 로컬 로그에서 조회되지 않았다.
