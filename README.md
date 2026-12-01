<img width="1920" height="1080" alt="StartImage_1920x1080" src="https://github.com/user-attachments/assets/4dab05c1-89cc-4385-8a56-81655b0d5285" />

# Last Outpost
![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.8-0E1128?logo=unrealengine)
![Platform](https://img.shields.io/badge/Platform-Windows-0078D6?logo=windows)
![Version](https://img.shields.io/badge/Version-v1.0.0-brightgreen)

## 🔗 Links

[![YouTube](https://img.shields.io/badge/GAMEPLAY-YouTube-FF0000?style=for-the-badge&logo=youtube&logoColor=white)](https://youtu.be/cfYMvVJaAmE)
[![Release](https://img.shields.io/badge/DOWNLOAD-RELEASE-2EA44F?style=for-the-badge&logo=github&logoColor=white)](../../releases/latest)
[![Project Overview](https://img.shields.io/badge/PROJECT%20OVERVIEW-PDF-E34F26?style=for-the-badge&logo=adobeacrobatreader&logoColor=white)](./Docs/Last_Outpost_Project_Overview.pdf)
[![Game Manual](https://img.shields.io/badge/GAME%20MANUAL-PDF-2563EB?style=for-the-badge&logo=readthedocs&logoColor=white)](./Docs/Last_Outpost_Manual.pdf)

## 프로젝트 소개

> 한정된 탄약과 지원 장비를 관리하며 몬스터 웨이브에서 살아남는 싱글플레이 TPS 웨이브 디펜스 게임

**Last Outpost**는 이상현상으로 이계와 연결된 지구를 배경으로 하는 3인칭 슈팅 게임입니다.  
플레이어는 작전 중 고립된 요원이 되어 컨테이너로 구성된 최후의 거점을 방어합니다. 전술 보조 드론과 수류탄, 항공폭격을 활용해 총 5개의 웨이브를 막아내고 끝까지 생존하는 것이 목표입니다.

단순히 모든 적을 처치하는 것뿐 아니라, **탄약과 수류탄, 항공폭격을 적게 사용할수록 더 높은 점수**를 얻도록 설계했습니다.

## C++ 이식

승리 점수, 웨이브 진행, 몬스터 풀을 C++로 이식했습니다. 기존 맵과 Blueprint UI를 사용해 원본 대비 점수 9건, 5웨이브의 총 121개체 스폰, 몬스터 재사용과 재시작을 검증했습니다.

[포트폴리오 사례](./Docs/Migration/Portfolio.md) · [최종 Windows 검증](./Docs/Migration/FinalValidation.md) · [AI 이식 CLI](./Docs/Migration/AIMigrationTool.md)

## 프로젝트 정보

| 항목 | 내용 |
| --- | --- |
| 장르 | TPS / Wave Defense / Action |
| 엔진 | Unreal Engine 5.8.3 (이식 기준 5.7.4) |
| 개발 방식 | Blueprint + C++ |
| 플레이 인원 | 싱글플레이 |
| 개발 인원 | 1인 개발 |
| 개발 기간 | 2026.07.03 ~ 2026.07.18 |

## 주요 기능

### 전투 및 무기

- 소총, 권총, 샷건, 수류탄 사용
- 무기별 탄창 크기, 예비 탄약, 대미지 및 발사 속도 적용
- 사격, 재장전, 무기 교체 애니메이션
- 샷건 펠릿 확산 처리
- 수류탄 및 항공폭격의 예상 착탄 지점과 폭발 범위 표시
- 지형 피격 흔적과 몬스터 피격 처리

### 플레이어

- 이동, 점프, 달리기, 앉기
- 좌우 몸 기울이기
- 1인칭·3인칭 시점 전환
- 1인칭 조준 시 ADS 확대
- 체력 및 사망 처리

### 몬스터 AI

- 스켈레톤, 드래고노이드, 무장 드래고노이드 3종
- Behavior Tree와 Blackboard 기반 플레이어 탐색·추적·공격
- 공격 범위 판정과 공격 몽타주 Anim Notify 기반 대미지 전달
- 목표 방향을 향한 보간 회전
- 머리 위 월드 스페이스 체력바
- 피격, 사망 애니메이션 및 비활성화 처리
- 스켈레톤의 무기와 라이트는 랜덤

### 웨이브 및 오브젝트 풀

- 총 5개의 웨이브
- 웨이브가 진행될수록 몬스터 종류와 수 증가
- 여러 스폰 지점에서 순차적으로 몬스터 배치
- 몬스터 종류별 20개체, 총 60개체를 미리 생성하는 Object Pool 적용
- 사망한 몬스터를 제거하지 않고 비활성화한 뒤 다음 웨이브에서 재사용

### 전술 보조 드론

- 플레이어를 일정 거리로 따라다니는 비행형 드론
- 주변 몬스터를 탐색해 가장 가까운 대상을 자동 공격
- 목표를 향한 부드러운 회전 및 공격 애니메이션

### 항공폭격

- 폭격 위치와 방향 미리보기
- 마우스 입력으로 실행 또는 취소
- 일정한 간격으로 이어지는 다중 폭발
- 넓은 범위의 몬스터에게 방사형 대미지 적용

### UI 및 게임 흐름

- 시작, 조작 방법, 승리, 패배 화면
- 체력, 탄약, 수류탄, 항공폭격 및 웨이브 정보 표시
- F1 조작 방법 안내
- 모든 웨이브 완료 시 승리, 플레이어 체력이 0이 되면 패배
- 남은 자원을 반영하는 점수 시스템

## 조작법
<img width="1672" height="941" alt="PopupImage" src="https://github.com/user-attachments/assets/f6f8ef28-d8a6-429d-a485-b3c8e6c964b1" />

| 입력 | 기능 |
| --- | --- |
| `WASD` / 방향키 | 이동 |
| `Space` | 점프 |
| `Left Shift` | 달리기 |
| `Left Ctrl` | 앉기 |
| `Q` / `E` | 왼쪽 / 오른쪽 몸 기울이기 |
| 마우스 왼쪽 | 사격 / 수류탄 투척 / 폭격 실행 |
| 마우스 오른쪽 | 조준(ADS) / 폭격 취소 |
| `R` | 재장전 |
| `1` | 소총 선택 |
| `2` | 권총 선택 |
| `3` | 샷건 선택 |
| `4` | 수류탄 선택 |
| `Tab` | 1인칭 / 3인칭 시점 전환 |
| `T` | 항공폭격 위치 지정 시작 |
| `F1` | 조작 방법 열기 / 닫기 |

## 웨이브 구성

| 웨이브 | 스켈레톤 | 드래고노이드 | 무장 드래고노이드 | 합계 |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 8 | 0 | 0 | 8 |
| 2 | 10 | 4 | 0 | 14 |
| 3 | 12 | 8 | 2 | 22 |
| 4 | 14 | 12 | 6 | 32 |
| 5 | 18 | 16 | 11 | 45 |
| **전체** | **62** | **40** | **19** | **121** |

## 게임 밸런스

### 플레이어

| 항목 | 수치 |
| --- | ---: |
| 최대 체력 | 120 |
| 걷기 속도 | 300 |
| 달리기 속도 | 600 |

### 몬스터

| 종류 | 체력 | 공격력 | 공격 범위 | 이동속도 |
| --- | ---: | ---: | ---: | ---: |
| 스켈레톤 | 15 | 5 | 200 | 400 |
| 드래고노이드 | 20 | 10 | 300 | 300 |
| 무장 드래고노이드 | 25 | 15 | 350 | 250 |

### 무기 및 지원 장비

| 장비 | 대미지 | 탄창 | 예비 탄약 / 수량 | 발사 간격 |
| --- | ---: | ---: | ---: | ---: |
| 소총 | 5 | 50 | 300 | 0.1초 |
| 권총 | 3 | 15 | 120 | 0.3초 |
| 샷건 | 펠릿당 8 | 16 | 32 | 1.0초 |
| 수류탄 | 최대 100 | - | 3개 | - |
| 항공폭격 | 폭발당 최대 150 | - | 2회 | 폭발 간격 0.2초 |

수류탄은 최대 450의 폭발 반경을 가지며, 항공폭격은 한 번 실행할 때 총 5회의 연속 폭발을 발생시킵니다. 게임 도중 별도의 탄약 보급 없이 시작할 때 가진 자원을 관리하며 마지막 웨이브까지 생존해야 합니다.

## 주요 Blueprint 구성

| Blueprint | 역할 |
| --- | --- |
| `BP_Character` | 이동, 시점, 체력, 무기 입력 및 사망 처리 |
| `BP_BaseWeapon` | `CurrentClip`, `MaxClip` 기반 공통 사격·탄약·재장전 처리 |
| `BP_Grenade` | 투척, 착탄 예측, 폭발 및 방사형 대미지 |
| `BP_AirStrike` | 폭격 미리보기와 연속 폭발 실행 |
| `BP_Drone` | 플레이어 추적, 적 탐색 및 자동 공격 |
| `BP_MonsterBase` | 몬스터 공통 체력, 공격, 피격, 사망 및 풀 반환 |
| `BP_Dragonide` | 드래고노이드 파생 몬스터 구현 |
| `BP_Skeleton` | 스켈레톤 파생 몬스터 구현 |
| `BP_MonsterPool` | 몬스터 사전 생성과 활성화·비활성화 관리 |
| `BP_WaveManager` | 웨이브 데이터, 스폰 수량 및 클리어 판정 관리 |
| `BT_Monster` | 몬스터 탐색·추적·공격 행동 흐름 |
| `WBP_UI` | 인게임 체력, 탄약 및 웨이브 정보 표시 |
| `WBP_StartMap` | 시작 메뉴와 게임 시작·조작 방법·종료 처리 |
| `WBP_StartHowTo` | 시작 화면 조작 방법 표시 |

> Blueprint 이름은 프로젝트 정리 과정에서 실제 에셋 이름에 맞게 일부 달라질 수 있습니다.

## 핵심 구현 방식

### 몬스터 상태 흐름

```text
Object Pool 대기
→ 웨이브에서 활성화
→ 플레이어 탐색
→ 추적 또는 공격
→ 체력 0
→ 사망 애니메이션
→ 충돌·이동·Tick 비활성화
→ Object Pool 반환
```

### 드론 행동 흐름

```text
플레이어와 거리 확인
→ 거리가 멀면 플레이어 추적
→ 주변 몬스터 탐색
→ 가장 가까운 대상 선택
→ 대상 방향으로 회전
→ 자동 공격
```

## 실행 방법

### 에디터에서 실행

1. Unreal Engine **5.8.3**과 C++ 빌드가 가능한 Visual Studio 및 Windows SDK를 설치합니다.
2. 저장소를 Clone하거나 ZIP 파일로 내려받습니다.
3. 프로젝트 폴더의 `.uproject` 파일을 실행합니다.
4. Unreal Editor에서 `StartMap`을 엽니다.
5. Play 버튼을 눌러 실행합니다.

### 패키징된 버전 실행

이식본을 패키징한 뒤 Windows 폴더의 `DefenceSurvival.exe`를 실행합니다. 실행 파일과 함께 생성된 폴더 구조를 유지합니다. [패키징과 검증](./Docs/Migration/FinalValidation.md)

기존 배포판은 배포 페이지에서 다운로드해 압축을 해제한 뒤 `LastOutpost.exe`를 실행합니다.

## 사용 기술

- Unreal Engine 5.8.3
- Blueprint 및 C++
- Behavior Tree / Blackboard
- AI Controller
- Animation Blueprint / Animation Montage / Anim Notify
- UMG
- Niagara
- Navigation System
- Object Pool Pattern
