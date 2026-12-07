# 40단계 일시정지 메뉴

게임 맵에서 Esc를 누르면 게임 시간이 멈추고, 커서와 함께 일시정지 메뉴가 열린다. Esc를 다시 누르거나 Resume을 선택하면 화면을 닫고 플레이를 이어간다. 메뉴를 열 때 연사 입력과 조작법 팝업을 정리한다. Main Menu는 현재 플레이를 종료하고 기존 StartMap 화면으로 돌아간다.

```powershell
& Tools/Migration/Phase22/BuildShipping.ps1 -Phase 40
& Tools/Migration/Phase22/VerifyPackagedFlow.ps1 -Phase 40
```

Win64 Shipping 실행 파일은 `Packaging/LastOutpost-Cpp-Win64-Phase40-20261204-012202/Windows/DefenceSurvival.exe`다. 네 맵 실행, Esc 메뉴 및 게임 시간 정지, Esc와 Resume 버튼으로 재개, Main Menu 버튼으로 StartMap 복귀를 자동 검증했다. 기존 마우스 입력, 견착 정렬, 5웨이브, 승패 후 재시작, 수류탄 검증도 통과했다. 실제 키보드·마우스 조작 및 화면 확인은 별도로 수행하지 않았다.

## 다음 단계

41단계는 배포 후보 검증이다. 개발 환경이 없는 Windows PC에서 패키지를 실행하고, 마우스 조작과 견착 사격, 수류탄 조준, 전투·투척 중 일시정지와 재개, 메인 메뉴 복귀 후 새 게임, 승패 후 재시작을 한 세션에서 확인한다.

[확인 가능한 토큰 기록](Phase40TokenUsage.csv)

CSV에는 승인 검토 토큰을 기록했다. 작업 응답의 토큰 기록은 로컬 로그에서 조회되지 않았다.
