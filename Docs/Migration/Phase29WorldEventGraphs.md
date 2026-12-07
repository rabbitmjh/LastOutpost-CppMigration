# 29단계 레벨과 기타 액터 EventGraph 정리

| 대상 | 삭제 전 | 삭제 후 |
|---|---:|---:|
| GameMap 레벨 BP | 46 | 0 |
| StartMap·WinEndMap·LostEndMap 레벨 BP | 24 | 0 |
| 공습 미리보기·투광등·몬스터 스폰 지점 | 9 | 0 |
| 권총·소총·샷건 자식 BP | 12 | 6 |
| 합계 | 91 | 6 |

레벨 초기화와 시작·승패 메뉴는 기존 C++ AOutpostLevelScript를 사용한다. 세 무기 자식 BP에는 각 BeginPlay 이벤트와 부모 BeginPlay 호출을 유지했다.

원본 맵 4개와 액터 BP 6개를 백업하고 SHA-256을 대조했다. 저장 없는 컴파일과 실제 저장에 동일한 삭제 계획을 적용했다. 맵 검사는 배치 액터 이름·클래스·루트 컴포넌트의 상대 변환, 스트리밍 레벨 목록, 기본 게임 모드를 비교한다. 분리된 에디터 프로세스에서 저장한 맵을 다시 열어 같은 검사를 실행한다.

첫 웨이브 검증에서 맵 저장 후 추가 스폰이 멈췄다. NavMesh 재빌드와 초기화하지 않은 월드의 맵 저장에서도 장거리 이동이 복구되지 않았다. 원본을 복구하고 편집기 월드로 GameMap을 초기화한 뒤 맵 전용 저장 경로를 적용했다. 저장 후 스폰 지점 네 곳의 좌표가 일치했고, 몬스터가 약 5,476유닛 거리에서 대상을 찾아 250유닛 안까지 접근했다.

최종 저장본의 그래프 감사에서 대상 EventGraph 외의 그래프와 Notify가 일치했다. 오프스크린 PIE에서 시작·게임·승패 지도 이동과 HUD, 4,293점 표시를 확인했다. 두 5웨이브 시나리오의 스폰 수는 8·14·22·32·45였고 패배 후 첫 웨이브 재시작을 확인했다. 플레이어 입력과 무기 사격·조준점, 공습 미리보기·취소·폭발 5회도 통과했다.

- 에셋별 결과는 [Phase29Results.csv](Phase29Results.csv)
- 커밋 전 토큰 사용량은 [Phase29TokenUsage.csv](Phase29TokenUsage.csv)

## 재검증

```powershell
& Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt -CommandletSource Tools/Migration/EventGraphBatch -Mode Inspect -Phase29 -VerifyWorldLayout
& Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt
& Tools/Migration/EventGraphBatch/Verify-EventGraphBatch.ps1 -Phase29
& Tools/Migration/Phase29/VerifyPhase29Runtime.ps1
```

그래프 비교에는 작업 전 Saved/phase29_before.tsv와 Saved/phase29_plan.tsv가 필요하다. 맵 비교 기준은 Saved/phase29_world_layout.tsv에 있다.
