# 바이오하자드 6 — UI Speed Tweaks

Steam판 바이오하자드 6용 ASI 모드입니다. OK 버튼이 하나인 메시지를 자동으로 확인하고, 저장·불러오기 메시지의 고정 대기 시간을 없앱니다. 타이틀, 메인 메뉴, 캠페인, Extra Content, 옵션, 일시정지 메뉴, 스킬 화면이 더 빨리 열리고 닫힙니다. 화면 등장 애니메이션은 10배속으로 재생하고, 화면 사이의 페이드는 짧게 줄입니다. Collections 애니메이션(타이틀 메뉴에서 들어갈 때의 연출, 탭 이동, 피규어 뷰어 진입)도 10배속으로 재생합니다.

[English](README.md)

## 설치

1. Steam에서 바이오하자드 6을 우클릭하고 **관리 → 로컬 파일 보기**를 선택하세요.
2. 게임을 종료한 상태에서 `RE6.UISpeedTweaks.asi`를 `BH6.exe` 옆에 복사하세요. 게임 폴더에 x86 ASI 로더가 필요합니다.
3. 게임을 실행하세요. `BH6.exe` 옆의 `RE6.UISpeedTweaks.log`에서 모드가 적용됐는지 확인할 수 있습니다.

모드를 제거하려면 게임을 종료하고 `RE6.UISpeedTweaks.asi`를 삭제하세요.

## 알려진 제한

- Chapter Select, Skill Settings, Agent Hunt, The Mercenaries 같은 메뉴를 처음 열 때는 게임이 데이터를 불러옵니다. 이 대기 시간은 줄지 않습니다.
- Continue와 Skill Settings 화면은 원래 애니메이션 속도로 재생합니다.

## 빌드

PATH에 i686 MinGW-w64 컴파일러를 추가한 뒤 [영문 README의 빌드 명령](README.md#build)을 실행하세요.
