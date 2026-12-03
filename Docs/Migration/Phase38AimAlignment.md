# 38단계 견착 조준축 보정

1인칭 견착 상태에서 FPS 카메라는 컨트롤러 시점을 사용했고, 총은 손 소켓과 애니메이션의 방향을 따랐다. 재현 결과 화면 조준 방향과 무기 ScopeCamera 축 사이에 소총·샷건 약 10.49도, 권총 약 1.92도의 편차가 있었다. 이 무기들의 ScopeCamera 전방은 무기 메시의 전방 축과 일치한다.

견착 중에는 플레이어 시점에 무기의 조준축을 맞춘다. 무기 에셋의 조준기 상대 회전을 유지하고, 견착을 풀거나 무기를 교체·보관·버리면 원래 상대 회전을 복원한다. 사격은 렌더링된 조준점으로 표적을 찾은 뒤 총구에서 해당 표적까지 엄폐물을 검사한다. 견착 사격의 총구 화염은 화면 중심의 발사 방향을 사용하며 샷건의 펠릿 분산은 기존 설정을 유지한다.

PIE에서 소총·권총·샷건 모두 화면 방향과 조준축 차이가 계측상 0도였다. 견착 중 입력 방향 변경에 약 13.7~14.4도로 반응했고, 세 무기 모두 화면 중앙의 표적에 피해를 줬다. 견착 해제 후 무기 상대 회전 복원과 일반 조준의 엄폐 판정도 통과했다.

```powershell
& Tools/Migration/Phase38/VerifyAim.ps1
& Tools/Migration/Phase25/Verify-Phase25Runtime.ps1 -ReticleOnly
& Tools/Migration/Phase22/BuildShipping.ps1 -Phase 38
& Tools/Migration/Phase22/VerifyPackagedFlow.ps1 -Phase 38
```

최종 Win64 패키지의 실행 파일은 Packaging/LastOutpost-Cpp-Win64-Phase38-20261204-004337/Windows/DefenceSurvival.exe다. 같은 IoStore를 사용한 Shipping 검증 바이너리에서도 소총의 화면과 조준축의 차이는 0.000도였다. 마우스 축, 5웨이브, 승패 후 재시작 및 수류탄 검증도 통과했다. 실제 손 조작과 화면 체감은 별도로 확인하지 않았다.

[확인 가능한 토큰 기록](Phase38TokenUsage.csv)

본 작업의 응답별 토큰 기록은 집계 시점 로컬 로그에서 확인되지 않았다. CSV에는 확인 가능한 승인 검토 기록만 있다.
