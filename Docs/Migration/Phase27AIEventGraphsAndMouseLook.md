# 27단계 몬스터·드론 EventGraph 정리와 마우스 시점 복구

## 마우스 시점

수정 전 데스크톱 PIE에서는 IA_MouseLook에 게임패드 오른쪽 스틱만 등록됐다. 직접 주입한 IA_MouseLook 값으로 두 카메라가 회전해 C++ 시점 처리 자체는 동작함을 확인했다. AOutpostPlayerController에 기존 IMC_MouseLook을 연결하고 터치 모드를 사용하지 않는 로컬 플레이어에게 등록했다. 이 컨텍스트는 Mouse2D를 IA_MouseLook에 연결한다.

수정 후 데스크톱 PIE에서 마우스 XY 축과 게임패드 스틱이 함께 등록됐다. 시점 액션을 주입했을 때 FPS와 TPS 모두 수평 40도, 수직 -30도 회전했다. 이 테스트는 실제 Windows 마우스 이동과 창 포커스 전환을 포함하지 않는다.

## AI 블루프린트 정리

몬스터·드론·몬스터 풀 에셋 14개의 EventGraph에서 303개 노드를 제거했다. 범위는 이전 실행 그래프 감사에서 지정한 에셋과 동일하다. 각 원본을 복사한 뒤 SHA-256을 비교하고, 다시 계산한 삭제 계획이 저장 없는 컴파일에서 나온 계획과 동일할 때 저장했다. BP_Drone 10개와 BP_MonsterBase 26개는 연결된 엔트리와 참조 때문에 남겼다. 나머지 12개 EventGraph는 노드 0개다.

저장 후 BT 조건 함수, AnimGraph, 상태 전환, Notify 및 범위 외 그래프의 노드와 연결이 일치했다. 감사 오류는 0건이다. 헤드리스 PIE에서 강제 터치 UI, 플레이어 입력, 조준점과 엄폐, 두 가지 5웨이브 시나리오, 패배 후 재시작, 몬스터 공격과 풀 재사용, 드론 추적·사격·범위 이탈이 통과했다. 장거리 NavMesh 확인에서 몬스터가 대상을 획득해 약 5,739에서 249.5 Unreal 단위까지 접근했다.

- 에셋별 결과는 [Phase27Results.csv](Phase27Results.csv)
- 커밋 전 토큰 사용량은 [Phase27TokenUsage.csv](Phase27TokenUsage.csv)

## 재검증

```powershell
& Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt
& Tools/Migration/EventGraphBatch/Verify-EventGraphBatch.ps1 -Phase27
& Tools/Migration/Phase27/VerifyPhase27Runtime.ps1
```

그래프 비교에는 작업 전 Saved/phase27_before.tsv와 Saved/phase27_plan.tsv가 필요하다. 런타임 검증은 앞 단계의 PIE 프로브와 장거리 탐색 프로브를 재사용한다.
