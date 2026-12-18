# TPS Shooting Range

Unreal Engine 5.8 (C++ + Blueprint)로 만든 **3인칭 사격 훈련장 + 교전 맵**입니다. 가천대학교 기말고사 대체 과제로 제작했습니다.

[kyw04/TPSProject](https://github.com/kyw04/TPSProject) (UE TPS 템플릿)를 기반으로 시작해, 아래 기능을 직접 구현했습니다.

## 주요 기능

### 훈련장 (60초 타임어택)
- 고정 / 좌우 이동 / 튀어나오는 표적 15개, 몸통 50점 · 헤드샷 100점
- 연속 명중 콤보 배율, **황금 표적**(점수 3배, 남은 시간 +3초), **미끼 표적**(-100점)
- 난이도 3단계(쉬움 / 보통 / 어려움), 결과 화면(점수 · 명중률 · 헤드샷 · 최고 콤보 · 등급)

### 교전 맵 (4분 생존 전투)
- 90m × 90m 맵: 건물 2채, 엄폐물, 시작 지점 근처에 무기 3종 배치
- AI 봇이 시선이 닿으면 예고선을 보여준 뒤 사격하고, 벽을 피해 접근
- 봇 3종: 일반 / 러셔(빠르고 약함) / 헤비(느리고 단단함)
- 회복 팩, 킬 피드, 피격 방향 표시, 봇 체력바, 교전 결과 화면

### 무기 (총 3종, 슬롯 2개)
| 무기 | 특징 |
|---|---|
| **SR** (저격총) | 볼트액션: 한 발 쏘고 장전, 고배율 스코프, 숨 참기 |
| **DMR** (지정사수소총) | 단발, 발사 템포 존재, 스코프 |
| **AR** (돌격소총) | 연사 / 단발 전환(B), 홀로그램 조준경 |

- 1번 = 왼쪽 어깨, 2번 = 오른쪽 어깨에 멘 총을 PUBG처럼 뽑고 집어넣는 궤적
- 무기별 반동, 탄 퍼짐, 발사음, 총구 섬광, 탄흔 / 불꽃 효과
- 로비에서 무기 2개를 고른 뒤 **교전 맵** 또는 **훈련장**으로 입장
- Tab 무기 창에서 버리기(우클릭) / 줍기(F) / 마우스 휠 전환

### 움직임과 자세
- 앉기(누르는 동안), 엎드리기, Q/E 기울이기(스프링 보간), 1인칭/3인칭, 어깨 전환
- 달리기(Shift), 조준 중 이동 감소, 앉기/엎드리기 시 탄 퍼짐 감소
- 스코프 흔들림과 숨 참기, 부드러운 반동 보간
- 본 직접 제어로 만든 보행 · 앉기 · 기울이기 애니메이션, 맨손 펀치 콤보

### UI
- Valorant 스타일 HUD (점수 / 타이머 / 체력 / 탄약)
- ESC 설정: 감도 4종(일반 / 조준 / 스코프 / 수직 배율) **마우스 슬라이더**와 키 재설정

## 조작

| 키 | 동작 |
|---|---|
| WASD / 마우스 | 이동 / 시점 |
| 좌클릭 | 발사 |
| 우클릭 길게 / 짧게 | 견착 / 스코프 |
| Shift + W | 달리기 (스코프 중 Shift = 숨 참기) |
| 1 / 2 / 휠 | 왼쪽 / 오른쪽 어깨 무기 꺼내기, 무기 전환 |
| X | 무기 해제 |
| R | 재장전 |
| B | 연사 / 단발 전환 (AR) |
| Q / E | 왼쪽 / 오른쪽 기울이기 |
| C (누르는 동안) / Z | 앉기 / 엎드리기 |
| V / T | 1인칭 전환 / 어깨 전환 |
| Tab / F | 무기 창 / 줍기 |
| G | 교전 맵 입장 · 훈련장 복귀 |
| Enter | 시작 / 재시작 |
| P / H | 일시정지 / 도움말 |
| ESC | 설정 (감도, 키 설정) |
| ↑ ↓ / F1 F2 F3 | 난이도 |

키는 ESC 설정에서 바꿀 수 있습니다.

## 실행 방법

### 요구 사항
- Unreal Engine **5.8**
- macOS (개발 / 테스트 환경). Windows는 빌드해 보지 않았습니다.

### 에디터에서 열기
```bash
git clone https://github.com/YeopSeung04/TPSProject-ShootingRange.git
cd TPSProject-ShootingRange
```
`TPSProject.uproject`를 더블클릭 → 빌드 확인 후 열기 → 레벨 `Lvl_TrainingRange`에서 Play.

### 패키징 (선택)
총 모델, 효과음, 애니메이션은 코드에서 경로로 불러오기 때문에 `Config/DefaultGame.ini`의 `DirectoriesToAlwaysCook`에 등록해 두었습니다. 패키징한 빌드에서도 소리와 모델이 그대로 나옵니다.

```bash
Engine/Build/BatchFiles/RunUAT.sh BuildCookRun -project=<경로>/TPSProject.uproject \
  -platform=Mac -clientconfig=Development -build -cook -stage -pak
```
결과물은 `Saved/StagedBuilds/Mac/`에 생성됩니다.

## 프로젝트 구조

```
Source/TPSProject/
  Public / Private
    TPSPlayer          플레이어: 무기, 자세, 조준, 인벤토리
    TrainingRangeManager 게임 상태: 훈련 / 교전 / 로비 / 설정 메뉴
    TrainingHUD        HUD, 스코프, 로비, 설정 화면
    TrainingBot        AI 봇 (마네킹 메시, 애니메이션, 판정)
    TrainingTarget     훈련장 표적
    CombatArena        교전 맵 (코드로 생성)
    TrainingInputSettings 감도 / 키 설정 저장
Content/               맵, 캐릭터, 무기 모델, 사운드
Docs/기획서.md          기획서 (기능별 상세 설명)
```

## 사용한 외부 에셋

| 항목 | 출처 | 라이선스 |
|---|---|---|
| 총기 모델 (SR / DMR / AR) | [Quaternius Ultimate Gun Pack](https://opengameart.org/) (OpenGameArt) | CC0 |
| 장전 효과음 | OpenGameArt `assaultriflereload1` | CC0 |
| 마네킹 캐릭터 / 기본 애니메이션 / StarterContent | Unreal Engine 기본 제공 에셋 | Epic 라이선스 (UE 프로젝트 내 사용) |
| 사격 효과음 (SR / DMR / AR) | 직접 합성 (무기별로 다른 소리) | - |

## 한계와 알려진 문제

- macOS에서만 테스트했습니다.
- 개발 빌드 기준이며, 탄도선 등 일부 디버그 표시가 포함됩니다.
- 봇 피격 모션은 정면 동작만 사용합니다.

## 문서

자세한 설계와 구현 내용은 [`Docs/기획서.md`](Docs/기획서.md)를 참고하세요.
