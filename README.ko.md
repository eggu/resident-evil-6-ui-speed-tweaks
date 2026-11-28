# 바이오하자드 6 — UI Speed Tweaks

확인 버튼 좀 그만 누르게 해 줘! 뭘 할 때마다 저장한다며 확인 버튼을 누르게 하고, 메뉴 하나 여는 데도 느린 연출을 기다리게 합니다. 이 모드는 그런 확인과 기다림을 줄여 게임으로 더 빨리 돌아가게 해 줍니다.

Steam판 바이오하자드 6용 ASI 모드입니다. OK 버튼이 하나인 메시지를 자동으로 확인하고, 저장·불러오기 메시지의 고정 대기 시간을 없앱니다. 타이틀, 메인 메뉴, 캠페인, Extra Content, 옵션, 일시정지 메뉴, 스킬 화면이 더 빨리 열리고 닫힙니다. 화면 등장 애니메이션과 화면 사이의 페이드를 4배속으로 재생합니다. Collections 애니메이션(타이틀 메뉴에서 들어갈 때의 연출, 탭 이동, 피규어 뷰어 진입)은 5배속으로 재생합니다. 기능마다 켜고 끄거나 속도를 설정 파일에서 바꿀 수 있습니다.

[English](README.md)

## 지원 환경

현재 Steam PC판 바이오하자드 6 1.1.0(Complete, 2023년 2월 28일 업데이트)을 지원합니다. 이 버전의 `BH6.exe` 파일 버전은 1.0.6.165입니다. 그 업데이트 이전의 1.0.6 실행 파일도 코드가 같아서 동작합니다. 게임 폴더의 ASI 파일을 불러오는 32비트 ASI 로더가 필요하며, Windows와 Wine에서 동작합니다. 그보다 오래된 패치나 다른 빌드에서는 아무것도 바꾸지 않고, 로그에 그 사실을 남깁니다.

## 설치

1. 게임을 종료하세요.
2. Steam에서 바이오하자드 6을 우클릭하고 **관리 → 로컬 파일 보기**를 선택하세요.
3. 압축 파일 안의 `RE6.UISpeedTweaks.asi`와 `RE6.UISpeedTweaks.ini`를 `BH6.exe` 옆에 복사하세요. 업데이트할 때 설정을 바꿔 둔 `RE6.UISpeedTweaks.ini`가 있다면 기존 파일을 그대로 두세요.
4. 게임을 실행하세요. `BH6.exe` 옆의 `RE6.UISpeedTweaks.log`에서 모드가 적용됐는지와 읽은 설정값을 확인할 수 있습니다.

압축 파일에는 ASI 로더가 들어 있지 않습니다. 아직 쓰고 있지 않다면 [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader)의 **Win32**용 `dinput8.dll`을 `BH6.exe` 옆에 넣으세요. 이미 `dinput8.dll`이 있다면 덮어쓰지 말고 먼저 백업하세요.

## 설정

텍스트 편집기로 `RE6.UISpeedTweaks.ini`를 고친 뒤 게임을 다시 실행하세요. 파일이 없으면 모드가 기본값으로 만듭니다. 속도는 배수이고, `1`이면 원래 속도입니다.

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

## 제거

게임을 종료하고 `RE6.UISpeedTweaks.asi`를 삭제하세요. `.ini`와 `.log` 파일도 지워도 됩니다. 이 모드는 게임 실행 파일이나 세이브 파일을 바꾸지 않습니다.

## 빌드

Python 3.10 이상과 `i686-w64-mingw32-gcc`가 필요합니다.

```sh
python3 build.py
```

결과물은 `dist/RE6-UI-Speed-Tweaks-1.0.0.zip`에 만들어집니다. 빌드에는 게임이 필요 없습니다.

## 라이선스

[MIT](LICENSE)
