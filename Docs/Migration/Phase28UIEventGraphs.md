# 28단계 UI·터치·프레임워크 EventGraph 정리

UI 8개, 터치 2개, 프레임워크 3개에서 EventGraph 노드 344개를 정리했다. 시작·도움말·승패 메뉴, HUD와 체력바, 터치 컨트롤, 플레이어 컨트롤러는 기존 C++ 실행 경로를 사용한다.

| 결과 | 에셋 수 | 삭제 후 EventGraph 노드 |
|---|---:|---:|
| EventGraph 비움 | 11 | 0 |
| WBP_HPBar | 1 | 9 |
| WBP_UI | 1 | 41 |

WBP_HPBar와 WBP_UI에는 연결된 엔트리와 참조를 유지했다. 원본 13개를 백업하고 SHA-256을 대조했다. 저장 전 계획이 저장 없는 컴파일 결과와 일치할 때만 적용했다. 위젯 트리의 이름·클래스·부모·자식 순서, 편집 가능한 슬롯 설정, 위젯 바인딩 이름을 삭제 전후에 비교했다.

오프스크린 렌더링 PIE에서 시작 메뉴와 도움말, 키보드에 매핑된 도움말 팝업 액션, 탄약 50→49와 체력 120→105 및 체력바 갱신, 승리 점수 4,293점과 승패 화면의 메뉴 복귀를 확인했다. NullRHI 실행에서는 HUD 갱신이 관측되지 않아 렌더링을 켜고 재실행했다. 강제 터치에서 위젯이 하나 생성되고 입력 회귀가 통과했다. 데스크톱에서 마우스 XY 축 등록과 1인칭·3인칭 회전도 다시 통과했다.

고정 범위로 저장 후 감사한 결과, 범위 외 그래프와 대상 에셋의 EventGraph 밖 그래프 및 Notify가 일치했다. 감사 오류는 0건이었다.

PC_MyController EventGraph의 IMC_MouseLook 참조는 제거됐으며 C++ 컨트롤러가 기존 마우스 매핑을 등록한다. Shipping IoStore에 이 에셋이 포함되는지는 32단계 새 패키지에서 확인한다.

- 에셋별 결과는 [Phase28Results.csv](Phase28Results.csv)
- 커밋 전 토큰 사용량은 [Phase28TokenUsage.csv](Phase28TokenUsage.csv)

## 재검증

```powershell
& Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase28_verification_seed.txt
& Tools/Migration/EventGraphBatch/Verify-EventGraphBatch.ps1 -Phase28
& Tools/Migration/Phase28/VerifyPhase28Runtime.ps1
```

구조 비교에는 작업 전 Saved/phase28_before.tsv와 Saved/phase28_plan.tsv가 필요하다. 검증 시드에는 기존 Cook 시드와 작업 전 감사 패키지를 함께 넣어, 의존성 목록에서 빠진 11개 패키지도 검사했다. 위젯 구조의 저장 전 검사 기준은 Saved/phase28_widget_layout.tsv에 있다.
