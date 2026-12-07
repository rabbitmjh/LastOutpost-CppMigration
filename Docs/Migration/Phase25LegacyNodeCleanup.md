# 25단계 — C++ 대체 Blueprint 실행 노드 정리

## 삭제 범위

23단계 후보 38개를 대상으로 현재 그래프의 실행·값 핀과 패키지 역참조를 다시 검사했다. 프로젝트 내 관련 패키지 18개에 Shipping 범위 밖의 `MainMap`, M4A1 컨트롤러·게임 모드·HUD 및 옛 무기 Blueprint가 포함된다. 삭제 후에도 남아 있을 함수 호출, `CreateDelegate`, 이름 기본값과 독립 실행 진입점을 확인했다. C++ 및 설정에서 후보 이벤트 이름의 호출 흔적도 확인했다.

| 에셋 | 삭제 | 내용 |
| --- | ---: | --- |
| `BP_Character` | 18 | C++ 입력 바인딩으로 대체한 Enhanced Input 노드 |
| `BP_BaseWeapon` | 13 | C++ 사격·피격 처리로 대체한 옛 호출과 이벤트 |
| `BP_WaveManager` | 6 | C++ 웨이브로 대체한 옛 호출과 이벤트 |

`BP_WaveManager`의 `SpawnOneMonster`는 `K2Node_CreateDelegate_2`의 함수 참조가 남아 있어 보존했다. 이후 해당 델리게이트와 타이머의 참조를 한 묶음으로 정리한다. [후보별 재감사](Phase25DeletionResults.csv)에 노드 ID별 삭제 여부를 기록했다.

삭제할 세 에셋의 원본을 복사해 SHA-256을 대조했다. 메모리 제거·컴파일 후에 대상 에셋만 저장했다. BT 조건 그래프와 AnimGraph를 건드리지 않았다.

## 회귀 검증

- UE 5.8 헤드리스 PIE에서 앉기·일어서기와 도중 역전, 피스톨 선택, 수류탄 투척, 샷건 재무장·재장전, 공습 선택을 통과했다.
- 일반·즉시 처치 두 경로에서 각각 8·14·22·32·45개체의 다섯 웨이브, 풀 재사용, 승리·패배 및 재시작 뒤 첫 스폰을 확인했다.
- 라이플 조준점 표적은 피해 5를 받았다. 엄폐물을 둔 뒤 표적 추가 피해는 0, 엄폐물 피해는 5였다.
- 삭제 후 재감사에서 37개 후보가 사라졌고 1개가 남았다. 24단계에 제거한 노드 6개는 돌아오지 않았으며 애니메이션 보존 목록 364개가 일치했다. 이 단계에서 신규 Shipping 패키지는 생성하지 않았다.
## 재현

```powershell
./Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt -CommandletSource Tools/Migration/Phase25 -Mode DryRun
./Tools/Migration/Phase25/Invoke-Phase25.ps1
./Tools/Migration/Phase25/Verify-Phase25Runtime.ps1
./Tools/Migration/BlueprintAudit/Invoke-Audit.ps1 -PackageSeed Saved/phase22_cooked.txt
./Tools/Migration/Phase25/Verify-Phase25.ps1 -Output Docs/Migration/Phase25DeletionResults.csv
```

[25단계 토큰 기록](Phase25TokenUsage.csv)은 커밋 준비 시점까지의 응답을 포함한다.
