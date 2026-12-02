# 13단계 출시 패키지 검증과 Blueprint 감사

## Win64 출시 패키지

UE 5.8.3 AutomationTool에서 Win64 Editor 및 Shipping을 빌드하고 맵 4개를 쿠킹했다. 압축 Pak·IoStore를 스테이징한 뒤 아카이브했다. AutomationTool 종료 코드는 0이며 쿠킹 요약은 오류 0건, 경고 19건이다. 경고에는 Audio Modulation 임포트, 기존 드론 애니메이션의 0 나눗셈과 레벨 폴리지 캐시가 포함된다. RecastNavMesh 타일 설정 불일치는 별도로 PIE 로그에서 확인했다.

워크스페이스의 배포 런처는 `Packaging/LastOutpost-Cpp-Win64-Phase13/Windows/DefenceSurvival.exe`에 있다. 패키지는 테스트 보조 코드 없이 빌드했다. 압축 IoStore 파일 목록은 로컬 `Saved/phase13_iostore.csv`에 있다.

### 실행 검증

| 환경 | 결과 |
| --- | --- |
| 배포 실행 파일 | 기본 런처는 오프스크린, 맵 4개는 NullRHI로 각각 12초 동안 기동했다. 다섯 실행 모두 초기화 후 동작했고 크래시 덤프를 생성하지 않았다. |
| 같은 IoStore의 검증용 Shipping 실행 파일 | 시작 버튼으로 게임에 진입한 뒤 8·14·22·32·45개체를 활성화했다. 승리 화면의 4,293점, 메뉴 복귀, 패배 전환, 재시작 후 HUD와 첫 웨이브를 확인했다. |
| 헤드리스 PIE | 일반 처치 및 스폰 직후 처치 모두 5개 웨이브, 121개체, 4,293점과 승리·패배 버튼, 재시작을 재확인했다. |

흐름 시험의 검증용 실행 파일은 출시본과 같은 쿠킹 데이터를 사용하고 버튼 클릭·피해 주입 및 관측값 기록만 추가했다. 출시 폴더에서 제거한 뒤 SHA-256으로 원본 Shipping 실행 파일이 유지된 것을 확인했다. 자동 시험은 무음으로 실행했다. 실제 오디오와 11단계의 장거리 내비게이션을 이번 시험에서는 판정하지 않았다.

## 출시 에셋 감사

UnrealPak에서 최종 IoStore의 파일명을 읽어 `/Game/` 패키지 이름으로 변환하고, 프로젝트의 동일 에셋에서 연결된 실행 핀을 조사했다. 게임 패키지 1,173개, Blueprint 또는 레벨 스크립트 58개와 애니메이션 알림 62건을 확인했다. Blueprint 실행 출구 172개 중 88개에서 이 프로젝트의 C++ 함수에 이어지는 연결을 확인했다. 함수 내부 입력의 순수 노드와 애니메이션 상태 머신은 이 실행 핀 집계의 범위 밖이며, 연결 가능한 함수 진입점도 집계에 들어간다.

[Blueprint 감사 CSV](./Phase13BlueprintAudit.csv)에 에셋별 패키지 포함 여부, 부모 클래스, 연결된 진입점과 호출 집계를 기록했다. 7단계 목록의 7개 에셋은 이번 IoStore에서 빠졌다. 여기에는 HUD가 엔진의 이미지 API로 전환한 뒤의 외부 HQUI 도우미, `MainMap` 및 미사용 상호작용 인터페이스 후보가 포함된다. 프로젝트 원본 에셋은 보존했다.

### 전체 이식에 남은 실행 로직

- `BP_Character.initializePlayer`에는 초기 총기 생성과 초기 상태 설정이 남아 있다. 게임 중 `IA_PickUp`은 `AssignWeaponToPickup_event`와 `PickupWeapon_event`의 추적·검증·교체 몽타주 제어를 사용한다.
- `DropDuplicatedWeapons`와 `dropWeapon_event`에서 떨어진 총기의 생성, 탄약 복사, 이전 무기 제거를 처리한다. 수류탄·일반 사격을 나누는 일부 입력 분기 역시 Blueprint 진입점에 있다.
- `BP_BaseWeapon.initializeWeapon`의 초기 물리 상태, 사격 몽타주·반동·명중 효과, 일부 애니메이션 업데이트와 알림은 여전히 Blueprint를 사용한다. 실제 발사·탄약·피해·재장전의 네이티브 연결은 그대로 들어 있다.
- 시각 에셋, UMG 레이아웃과 행동 트리 설정은 기존 에셋을 사용한다. 패키지 안에 그래프가 있다는 사실만으로 플레이 중 실행되는지 판정할 수 없다.

## 재현 위치

감사 원본은 로컬 `Saved/phase13_cooked_inventory.tsv`와 `Saved/phase13_cooked.txt`, 빌드 로그는 `Saved/Logs/Phase13UAT.log`에 있다. PIE 및 배포 실행 로그는 `Saved/phase13_flow.jsonl`, `Saved/phase13_packaged_smoke.jsonl`, `Saved/phase13_packaged_flow.txt`에 있다.

## AI 사용량

[13단계 응답별 CSV](./Phase13TokenUsage.csv)에 Codex와 자동 승인 검토의 입력, 캐시 입력, 출력 및 총 토큰을 저장했다. 커밋을 준비하는 시점까지 집계했다. 기록 저장 이후 최종 응답은 이 집계에 포함되지 않는다. 외부 이식 API 호출은 없었다.

| 구간 | 응답 수 | 입력 | 캐시 입력 | 출력 | 총 토큰 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 자동 승인 검토 | 8 | 365,047 | 328,064 | 1,101 | 366,148 |
| Codex | 39 | 13,472,704 | 13,428,352 | 18,076 | 13,490,780 |
| 합계 | 47 | 13,837,751 | 13,756,416 | 19,177 | 13,856,928 |
