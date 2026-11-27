# 바이오하자드 6 — UI Speed Tweaks

확인 버튼 좀 그만 누르게 해 줘! 뭘 할 때마다 저장한다며 확인 버튼을 누르게 하고, 메뉴 하나 여는 데도 느린 연출을 기다리게 합니다. 이 모드는 그런 확인과 기다림을 줄여 게임으로 더 빨리 돌아가게 해 줍니다.

Steam판 바이오하자드 6용 ASI 모드입니다. OK 버튼이 하나인 메시지를 자동으로 확인하고, 저장·불러오기 메시지의 고정 대기 시간을 없앱니다. 타이틀, 메인 메뉴, 캠페인, Extra Content, 옵션, 일시정지 메뉴, 스킬 화면이 더 빨리 열리고 닫힙니다. 화면 등장 애니메이션과 화면 사이의 페이드를 4배속으로 재생합니다. Collections 애니메이션(타이틀 메뉴에서 들어갈 때의 연출, 탭 이동, 피규어 뷰어 진입)은 5배속으로 재생합니다. 기능마다 켜고 끄거나 속도를 설정 파일에서 바꿀 수 있습니다.

[English](README.md)

## 설치

1. Steam에서 바이오하자드 6을 우클릭하고 **관리 → 로컬 파일 보기**를 선택하세요.
2. 게임을 종료한 상태에서 `RE6.UISpeedTweaks.asi`를 `BH6.exe` 옆에 복사하세요. 게임 폴더에 x86 ASI 로더가 필요합니다.
3. 게임을 실행하세요. `BH6.exe` 옆의 `RE6.UISpeedTweaks.log`에서 모드가 적용됐는지 확인할 수 있습니다.

모드를 제거하려면 게임을 종료하고 `RE6.UISpeedTweaks.asi`를 삭제하세요.

## 설정

모드를 넣고 게임을 처음 실행하면 `BH6.exe` 옆에 `RE6.UISpeedTweaks.ini`가 만들어집니다. 메모장 같은 텍스트 편집기로 열어 값을 바꾼 뒤 게임을 다시 실행하세요. 속도는 배수이고, `1`이면 원래 속도입니다.

| 섹션 | 항목 | 기본값 | 범위 | 바꾸는 것 |
|---|---|---|---|---|
| `[Menu]` | `AnimationSpeed` | 4 | 1–10 | 메뉴 화면이 나타나고 사라지는 애니메이션 |
| `[Menu]` | `TransitionFadeSpeed` | 4 | 1–4 | 캠페인 → Chapter Select처럼 메뉴 화면 사이의 페이드 |
| `[Collection]` | `TransitionSpeed` | 5 | 1–10 | Collections 애니메이션 |
| `[Dialog]` | `AutoConfirmSingleOK` | 1 | 0–1 | OK 버튼이 하나인 메시지 자동 확인 |
| `[Save]` | `SkipMessageWait` | 1 | 0–1 | 저장·불러오기 메시지의 고정 대기 시간 제거 |

범위를 벗어난 값은 가장 가까운 허용값으로 바뀝니다. 실제로 적용된 값은 `RE6.UISpeedTweaks.log`에 기록됩니다.

## 알려진 제한

- Chapter Select, Skill Settings, Agent Hunt, The Mercenaries 같은 메뉴를 처음 열 때는 게임이 데이터를 불러옵니다. 이 대기 시간은 줄지 않습니다.
- Continue와 Skill Settings 화면은 원래 애니메이션 속도로 재생합니다.

## 빌드

PATH에 i686 MinGW-w64 컴파일러를 추가한 뒤 [영문 README의 빌드 명령](README.md#build)을 실행하세요.
