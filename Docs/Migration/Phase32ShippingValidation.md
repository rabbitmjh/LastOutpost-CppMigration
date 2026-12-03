# 32단계 Win64 Shipping 검증

배포 파일은 Packaging/LastOutpost-Cpp-Win64-Phase32-20261203-160731/Windows/DefenceSurvival.exe다. UE 5.8에서 Win64 Shipping으로 새로 빌드하고 Oodle 압축 IoStore로 패키징했다. 실행에는 Windows 폴더 전체가 필요하다.

| 검증 | 결과 |
|---|---|
| IoStore 프로젝트 패키지 | 1,193개. 기존 1,178개를 포함하고 15개가 추가됐다. |
| 포함 확인 | StartMap, GameMap, WinEndMap, LostEndMap, IMC_MouseLook, IA_MouseLook, 발소리 큐, 소총 사격 큐, 오디오 SFX 버스 및 패치 |
| 배포 실행 파일 | 맵별로 독립 실행해 각 12초 이상 정상 기동을 확인했다. |
| 패키지 마우스 | 같은 IoStore에서 실행한 검증용 Shipping 바이너리에서 모의 MouseX·MouseY 입력으로 yaw 2.80도, pitch 2.10도 회전했다. |
| 패키지 진행 | 웨이브 수 8·14·22·32·45, 승리 점수 4,293점, 패배 후 시작 메뉴 복귀 및 웨이브 1 재시작 |
| 오디오 | 오프스크린 PIE에서 WASAPI 장치를 열고 이동 속도 300 및 탄창 50→49를 확인했다. 믹서 WAV는 188,416프레임, PCM 최대 진폭 4,539였다. |

첫 Cook에서 기존 오디오 에셋이 참조하는 AudioModulation 클래스 로드 경고가 확인됐다. 프로젝트에서 플러그인을 활성화하고 패키지를 새로 만들었다. 재패키징 후 해당 클래스 로드 경고가 사라졌다.

패키지 입력 검사는 맵 전환 뒤 Enhanced Input의 매핑 재구성을 기다린 뒤에 수행한다. 별도 검증용 바이너리를 제거하고 배포 바이너리의 SHA-256이 실행 전후 같은지 확인했다. 오디오 검사는 포커스에 따른 음소거를 테스트 프로세스에서만 해제해 WAV를 캡처했다. 물리 스피커나 헤드폰 청취는 별도로 확인해야 한다.

배포 Shipping 바이너리 SHA-256

```
CC351484C3F520072476CAABBB774237B8BF8DEB17321E8B2A26BD8D5686EE3D
```

검증 기록은 Saved/phase32_shipping_smoke.csv, Saved/phase32_packaged_flow.txt, Saved/phase32_cooked.txt 및 Saved/phase32_audio.json에 있다. 오디오 믹서 캡처는 Saved/BouncedWavFiles/Phase32_Mixer.wav다.

[커밋 전 토큰 기록](Phase32TokenUsage.csv)
