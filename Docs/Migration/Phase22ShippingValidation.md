# 22단계 — UE 5.8 Win64 Shipping 패키지 검증

- UE 5.8.3 Win64 Development Editor와 Shipping 빌드, 네 맵의 신규 cook, 압축 Pak·IoStore 패키징과 아카이브가 성공했다. cook은 오류 0건, 경고 17건이다.
- 배포 실행 파일로 StartMap, GameMap, WinEndMap, LostEndMap을 각각 12초 동안 기동했다. 네 실행 모두 초기 종료나 크래시가 없었다.
- 동일 IoStore를 읽는 별도 Shipping 검증 실행 파일에서 시작 버튼, 8·14·22·32·45개체의 다섯 웨이브, 승리 점수 4,293, 메뉴 복귀, 패배, 재시작 뒤 HUD와 첫 웨이브를 확인했다. 검증 프로그램은 배포 폴더에서 제거했고 원본 Shipping 실행 파일의 SHA-256을 확인했다.
- 최종 Editor 회귀 시험에서 드론의 추적·오버랩 진입·이탈과 공격 피해 10을 확인했다. 라이플 조준점과 총구 엄폐 시험에서는 최초 표적 피해 5, 엄폐 후 추가 표적 피해 0, 엄폐 피해 5를 확인했다.

배포 경로는 [Win64 실행 파일](../../Packaging/LastOutpost-Cpp-Win64-Phase22-20261203-015645/Windows/DefenceSurvival.exe)이다. Shipping 게임 바이너리 SHA-256은 **76E4BC42B2AA5E883898CAEA555C9A33893D73150E69971DC4D25D7D2175BC29**이다.

새 IoStore의 프로젝트 패키지 1,178개를 [21단계 재감사](Phase21NavigationAudit.md)에 대조했다. 테스트는 렌더링과 오디오를 끄고 실행했다. WASAPI 장치 초기화는 별도 21단계에서 확인했고 실제 발소리·사격음의 가청 출력은 미판정이다.

[예약 실행 토큰 기록](Phase19-22TokenUsage.csv)
