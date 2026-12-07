<p align="center">
  <img src="./Content/Blueprints/UI/StartMap/StartImage_1920x1080.png" alt="Last Outpost 메인 화면" width="100%">
</p>

# Last Outpost · Blueprint to C++ Migration

![Unreal Engine](https://img.shields.io/badge/Unreal_Engine-5.8.3-0E1128?logo=unrealengine)
![C++](https://img.shields.io/badge/C%2B%2B-00599C?logo=cplusplus)
![Blueprint](https://img.shields.io/badge/Blueprint-1572B6)
![Windows](https://img.shields.io/badge/Windows-Win64-0078D6?logo=windows)
![Status](https://img.shields.io/badge/Migration-Validated-2EA44F)

> 기존 Blueprint 기반 싱글플레이 TPS 웨이브 디펜스 게임을 UE 5.8.3으로 전환하고, 핵심 게임 로직을 C++로 이식한 AI 활용 프로젝트입니다.

[![Migration](https://img.shields.io/badge/C%2B%2B-이식_브랜치-00599C?style=for-the-badge&logo=github)](https://github.com/rabbitmjh/LastOutpost-CppMigration/tree/cpp-migration)
[![Original](https://img.shields.io/badge/Blueprint-원본_저장소-333333?style=for-the-badge&logo=github)](https://github.com/rabbitmjh/UnrealBlueprintGame)
[![Gameplay](https://img.shields.io/badge/PLAY-원본_플레이_영상-FF0000?style=for-the-badge&logo=youtube&logoColor=white)](https://youtu.be/cfYMvVJaAmE)
[![Original release](https://img.shields.io/badge/DOWNLOAD-원본_배포판-2EA44F?style=for-the-badge)](https://github.com/rabbitmjh/UnrealBlueprintGame/releases)

## 프로젝트 개요

한정된 탄약과 지원 장비를 활용해 컨테이너 거점에서 총 5개의 몬스터 웨이브를 방어하는 게임입니다. 소총·권총·샷건, 수류탄, 항공폭격, 자동 공격 드론을 사용하며 남은 자원이 최종 점수에 반영됩니다.

| 항목 | 내용 |
| --- | --- |
| 원본 개발 | 2026.07.03 ~ 2026.07.18 · 1인 개발 · UE 5.7.4 Blueprint |
| C++ 이식 | 2026.12.01 · UE 5.8.3 · C++ + Blueprint |
| 플랫폼 / 장르 | Windows · 싱글플레이 TPS / Wave Defense |
| 이식 대상 | 승리 점수, 웨이브 진행, 몬스터 오브젝트 풀 |
| AI 활용 | Codex 기반 그래프 분석, 코드 작성, 에셋 연결, 빌드·회귀 검증 및 토큰 기록 |
| 검증 상태 | 에디터 자동 회귀 검증, Win64 Shipping 패키징 및 기동 확인 |

원본 기준 커밋은 [`d3fb1a9`](https://github.com/rabbitmjh/LastOutpost-CppMigration/commit/d3fb1a948ab6a76bac75f92966153ee71ac0cf67)입니다. `main`은 UE 5.7 Blueprint 기준 게임을 보관하며, 이식된 UE 5.8.3 프로젝트와 검증 문서는 [`cpp-migration`](https://github.com/rabbitmjh/LastOutpost-CppMigration/tree/cpp-migration)에서 확인할 수 있습니다.

## 핵심 성과

| 검증 항목 | 결과 |
| --- | --- |
| 점수 계산 | 원본 Blueprint 및 C++ 직접 호출·승리 위젯 기준 입력 **9건 일치** |
| 웨이브 | **5웨이브, 총 121개체** 활성화 (8 / 14 / 22 / 32 / 45) |
| 오브젝트 풀 | 몬스터 3종 × 20개체 = 초기 **60개체**, 기준 시나리오 **동일 액터 32개** 재사용 |
| 게임 흐름 | 승리 4,293점, 패배 후 재시작 및 첫 웨이브 스폰 확인 |
| 경계 조건 | 스폰 직후 적을 처치하는 시나리오에서도 5웨이브·121개체 활성화 |
| Windows 배포 | Win64 Shipping 패키징 성공, 기본 런처 및 4개 맵 기동 확인 |

검증은 헤드리스 PIE의 자동 시나리오와 패키지 기동 검사에서 수행했습니다. 패키지 내 전체 직접 플레이와 UI 렌더링은 별도 확인 범위입니다. [최종 검증 기록](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/FinalValidation.md)

## C++ 이식과 설계

| 원본 시스템 | C++ 구현 | Blueprint 연결 |
| --- | --- | --- |
| 승리 점수 | `UOutpostScoreLibrary::CalculateVictoryScore` | `WBP_WinEndMap`에서 함수 호출 |
| 웨이브 진행 | `AOutpostWaveManager` | 기존 `BP_WaveManager`의 부모 클래스로 연결 |
| 몬스터 풀 | `AOutpostMonsterPool` | 기존 `BP_MonsterPool`의 부모 클래스로 연결 |

기존 GameInstance의 결과 저장, HUD, 스폰 위치 탐색, 몬스터 활성화·비활성화와 AI·애니메이션을 재사용합니다. 웨이브 데이터와 풀 설정은 Blueprint 자식 클래스의 `Waves`, `PoolEntries`에서 관리합니다.

### 웨이브 종료 조건 개선

스폰 대기열이 남아 있을 때 생존 수가 일시적으로 0이 되면 웨이브가 조기에 종료될 수 있습니다. 대기열 소진과 생존 개체 수를 함께 확인하도록 C++에서 종료 조건을 구성했습니다.

```mermaid
flowchart TD
    A["스폰 타이머"] --> B{"대기열에 적이 있는가?"}
    B -->|예| C["풀에서 적 획득 및 활성화"]
    C --> A
    B -->|아니요| D{"생존 개체 수가 0인가?"}
    D -->|아니요| E["몬스터 사망 알림 대기"]
    E --> D
    D -->|예| F["다음 웨이브 또는 승리"]
```

유효한 스폰 위치나 풀 개체를 얻지 못하면 같은 대기열 항목을 다음 타이머에 다시 처리합니다. [웨이브·풀 구현 및 검증](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/WavePoolMigration.md)

## AI 활용 및 토큰 기록

원본 실행 기준 수집, 엔진 전환, C++ 이식, 자동 검증 과정에 Codex를 활용했습니다. 별도로 OpenAI Responses API를 호출하고 요청 및 재시도별 사용량을 저장하는 Node.js CLI를 구현했습니다.

- 입력·캐시 입력·출력·추론 출력·총 토큰을 응답별로 기록
- 작업 ID 및 실행 ID로 사용량 집계, 누락된 사용량과 미완료 요청 표시
- 모의 HTTP 응답을 이용한 CLI 테스트 4건 통과
- 실제 이식은 Codex로 수행했으며 CLI의 유료 API 요청은 실행하지 않았습니다.

| 단계 | 실측 총 토큰 |
| --- | ---: |
| 1. 원본 기준 검증 | 9,538,603 |
| 2. UE 5.8 전환 | 19,883,298 |
| 3. AI CLI 구현 | 1,899,301 |
| 4. 점수 이식 | 8,906,995 |
| 5. 웨이브·풀 이식 | 10,868,654 |
| 6. 최종 검증 | 9,425,716 |
| **확인된 합계 (응답 371건)** | **60,522,567** |

집계 대상은 Codex 응답과 연결된 자동 승인 검토입니다. 입력 60,419,590개 중 캐시 입력은 59,719,680개이며, 출력은 102,977개입니다. 캐시 입력은 입력의 일부입니다. 1단계 선행 클라우드 조사 사용량은 미확인입니다.

[CLI 사용 방법](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/AIMigrationTool.md) · [단계별 토큰 CSV 및 검증 범위](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/FinalValidation.md#ai-사용량)

## 실행 방법

### C++ 이식본

1. Unreal Engine **5.8.3**, Visual Studio C++ 빌드 도구 및 Windows SDK 설치
2. 이식 브랜치를 클론

```bash
git clone -b cpp-migration https://github.com/rabbitmjh/LastOutpost-CppMigration.git
cd LastOutpost-CppMigration
```

3. `DefenceSurvival.uproject` 열기 및 C++ 모듈 빌드
4. `StartMap`에서 Play 실행

패키징한 이식본은 Windows 디렉터리의 `DefenceSurvival.exe`에서 실행합니다. 패키징 데이터와 생성된 하위 폴더를 함께 유지합니다.

### Blueprint 원본

원본 배포판 또는 UE 5.7.4 프로젝트는 [원본 저장소](https://github.com/rabbitmjh/UnrealBlueprintGame)에서 확인할 수 있습니다.

## 조작법

| 입력 | 기능 |
| --- | --- |
| WASD / 방향키 · Space | 이동 · 점프 |
| Left Shift · Left Ctrl | 달리기 · 앉기 |
| Q / E | 좌우 기울이기 |
| 마우스 좌 / 우클릭 | 사격·투척·폭격 실행 / 조준·폭격 취소 |
| R · 1~4 | 재장전 · 무기 선택 |
| Tab · T · F1 | 시점 전환 · 항공폭격 지정 · 조작 안내 |

## 문서

| 문서 | 내용 |
| --- | --- |
| [포트폴리오 사례](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/Portfolio.md) | 핵심 구현 및 문제 해결 |
| [Blueprint 기준 실측](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/Baseline.md) | 점수 산식, 웨이브·풀 원본 실행값 |
| [UE 5.8 전환](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/UE58Validation.md) | 엔진 전환 및 패키징 검증 |
| [점수 이식](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/ScoreMigration.md) | 승리 점수 9건 대조 |
| [웨이브·풀 이식](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/WavePoolMigration.md) | C++ 설계와 경계 조건 검증 |
| [AI 이식 CLI](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/AIMigrationTool.md) | 사용 방법 및 토큰 기록 |
| [최종 검증](https://github.com/rabbitmjh/LastOutpost-CppMigration/blob/cpp-migration/Docs/Migration/FinalValidation.md) | Win64 Shipping, 회귀 검증, 단계별 사용량 |
| [원본 프로젝트 소개 PDF](https://github.com/rabbitmjh/UnrealBlueprintGame/blob/main/Docs/Last_Outpost_Project_Overview.pdf) | 원본 게임 상세 |
| [원본 게임 매뉴얼 PDF](https://github.com/rabbitmjh/UnrealBlueprintGame/blob/main/Docs/Last_Outpost_Manual.pdf) | 게임 규칙·조작법 |
