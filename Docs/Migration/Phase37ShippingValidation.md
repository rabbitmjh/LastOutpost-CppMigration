# 37단계 최종 Win64 Shipping 패키지

실행 경로는 Packaging/LastOutpost-Cpp-Win64-Phase37-20261203-220638/Windows/DefenceSurvival.exe다. Windows 폴더 전체를 유지한다.

- UE 5.8로 Win64 Shipping을 새로 빌드했다. 프로젝트 IoStore 패키지 1,193개는 33단계 패키지 목록과 일치했다. 목록에서 35단계의 BP_MonsterBase와 BP_Character, 마우스 매핑, 수류탄과 발소리·소총 사격 큐를 확인했다. 제작 도구 FootstepEffectTagModifier는 목록에 없었다.
- 배포 바이너리에 맵 인자를 전달한 기동 검사 4건이 각각 12초 통과했다. 같은 IoStore를 사용하는 별도 Shipping 검증 바이너리에서 시작 메뉴→GameMap→승리·패배 맵→시작 메뉴→재시작을 실제로 전환했다.
- 모의 마우스 입력으로 yaw 2.80도, pitch 2.10도가 움직였고, 5웨이브 스폰 수는 8·14·22·32·45였다. 승리 점수는 4,293점이었다.
- 수류탄은 48.9cm 상승한 뒤 하강했고 도화선 2.50초와 재고 1개 차감을 확인했다. 검증 바이너리를 배포본에서 제거했고 배포 바이너리의 SHA-256은 실행 전후 일치했다.
- Cook은 오류 0건과 기존 경고 3건을 기록했다. 36단계에서 지형 충돌과 장거리 길찾기를 확인했다. 배포 폴더에는 별도 필수 구성 요소 설치 파일이 없으며, 별도 Windows PC의 실제 입력과 청취는 34단계의 미검증 항목으로 남아 있다.

SHA-256 `25BFAADCFD17763E47B1D8A119C355605A57ACD2291D7B299FCF6CBCCBA87D9D`

[36단계 에셋 경고 점검](Phase36AssetWarningReview.md) · [36·37단계 확인 가능한 세션 토큰 기록](Phase36-37TokenUsage.csv)

본 작업의 응답별 토큰 기록은 집계 시점 로컬 로그에서 확인되지 않았다. CSV에는 확인 가능한 승인 검토 토큰만 있다.
