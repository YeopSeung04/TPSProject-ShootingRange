#include "TrainingRangeManager.h"
#include "TrainingInputSettings.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Containers/Ticker.h"

#include "TrainingHUD.h"
#include "TrainingBot.h"
#include "CombatArena.h"
#include "TPSPlayer.h"
#include "TrainingScorePopup.h"
#include "TrainingSaveGame.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/DamageType.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWaveProcedural.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

ATrainingRangeManager::ATrainingRangeManager()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool ATrainingRangeManager::bLobbyActive = false;

void ATrainingRangeManager::BeginPlay()
{
	Super::BeginPlay();
	bLobbyActive = false;

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->ClientSetHUD(ATrainingHUD::StaticClass());
		EnableInput(PC);
		BindInput();
	}

	if (bDebugOpenMenu)
	{
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([this]() { ToggleMenu(); MenuRow = 5; }), 1.0f, false);
	}

	{
		// 교전 맵: 훈련장에서 멀리 떨어진 곳(+Y 300m)에 생성
		FVector Origin = GetActorLocation() + FVector(0.f, 30000.f, 0.f);
		FHitResult H;
		if (GetWorld()->LineTraceSingleByChannel(H, GetActorLocation() + FVector(0.f, 0.f, 200.f), GetActorLocation() - FVector(0.f, 0.f, 600.f), ECC_Visibility))
			Origin.Z = H.ImpactPoint.Z;
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Arena = GetWorld()->SpawnActor<ACombatArena>(ACombatArena::StaticClass(), Origin, FRotator::ZeroRotator, SP);
	}
	TimeLeft = SessionDuration;
	Ammo = MagazineSize;
	LoadBest();
	BuildRangeDecor();
	if (bRunSelfTest)
		GetWorldTimerManager().SetTimer(SelfTestTimer, this, &ATrainingRangeManager::RunSelfTest, 0.5f, false);
	SpawnTargets(); // Ready 상태에서도 표적을 보여준다(맞아도 점수는 오르지 않음)
	if (bShowLobby)
		GetWorldTimerManager().SetTimerForNextTick(this, &ATrainingRangeManager::OpenLobby);
}

// 설정 메뉴에서 "새 키"를 받기 위한 Slate 입력 전처리기 (일시정지 중에도 동작)
class FKeyCaptureProcessor : public IInputProcessor
{
public:
	TFunction<void(const FKey&)> OnKey;
	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& E) override
	{
		if (OnKey) OnKey(E.GetKey());
		return true; // 게임으로 전달하지 않음
	}
	virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent& E) override
	{
		if (OnKey) OnKey(E.GetEffectingButton());
		return true;
	}
	virtual const TCHAR* GetDebugName() const override { return TEXT("TrainingKeyCapture"); }
};

void ATrainingRangeManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndKeyCapture();
	if (bMenuOpen)
	{
		FTrainingInput::Save();
		bMenuOpen = false;
	}
	Super::EndPlay(EndPlayReason);
}

void ATrainingRangeManager::BindInput()
{
	if (!InputComponent)
		return;
	FTrainingInput::EnsureLoaded();
	AppliedKeysVersion = FTrainingInput::KeysVersion;
	InputComponent->KeyBindings.Empty();

	auto Bind = [&](const FKey& Key, EInputEvent Ev, void (ATrainingRangeManager::*Fn)(), bool bPausedOk)
	{
		FInputKeyBinding& B = InputComponent->BindKey(Key, Ev, this, Fn);
		B.bExecuteWhenPaused = bPausedOk;
	};
	// 재설정 가능한 키
	Bind(FTrainingInput::GetKey(ETrainingAction::Start), IE_Pressed, &ATrainingRangeManager::OnStartPressed, true);
	Bind(FTrainingInput::GetKey(ETrainingAction::Reload), IE_Pressed, &ATrainingRangeManager::OnReloadPressed, false);
	Bind(FTrainingInput::GetKey(ETrainingAction::Help), IE_Pressed, &ATrainingRangeManager::OnHelpPressed, true);
	Bind(FTrainingInput::GetKey(ETrainingAction::Combat), IE_Pressed, &ATrainingRangeManager::ToggleCombat, false);
	Bind(EKeys::L, IE_Pressed, &ATrainingRangeManager::OnLobbyKey, false);
	{
		FInputKeyBinding& LB = InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ATrainingRangeManager::OnLobbyClick);
		LB.bConsumeInput = false;       // 플레이어의 사격 입력을 막지 않는다
		LB.bExecuteWhenPaused = true;
	}
	Bind(FTrainingInput::GetKey(ETrainingAction::Pause), IE_Pressed, &ATrainingRangeManager::TogglePause, true);
	// 메뉴 선택용 Enter (시작 키를 바꿨을 때도 메뉴에서는 Enter가 동작)
	if (FTrainingInput::GetKey(ETrainingAction::Start) != EKeys::Enter)
		Bind(EKeys::Enter, IE_Pressed, &ATrainingRangeManager::OnMenuEnter, true);
	// 고정 키
	Bind(EKeys::Escape, IE_Pressed, &ATrainingRangeManager::ToggleMenu, true);
	Bind(EKeys::Up, IE_Pressed, &ATrainingRangeManager::OnDifficultyUp, true);
	Bind(EKeys::Down, IE_Pressed, &ATrainingRangeManager::OnDifficultyDown, true);
	Bind(EKeys::Left, IE_Pressed, &ATrainingRangeManager::OnMenuAdjustLeft, true);
	Bind(EKeys::Left, IE_Repeat, &ATrainingRangeManager::OnMenuAdjustLeft, true);
	Bind(EKeys::Right, IE_Pressed, &ATrainingRangeManager::OnMenuAdjustRight, true);
	Bind(EKeys::Right, IE_Repeat, &ATrainingRangeManager::OnMenuAdjustRight, true);
	Bind(EKeys::F1, IE_Pressed, &ATrainingRangeManager::OnEasy, false);
	Bind(EKeys::F2, IE_Pressed, &ATrainingRangeManager::OnNormal, false);
	Bind(EKeys::F3, IE_Pressed, &ATrainingRangeManager::OnHard, false);
}

void ATrainingRangeManager::ToggleMenu()
{
	if (bCapturingKey)
		return; // 키 입력 대기 중에는 전처리기가 ESC를 가로챈다
	bMenuOpen = !bMenuOpen;
	if (bMenuOpen)
	{
		MenuRow = 0;
		if (APlayerController* PCm = UGameplayStatics::GetPlayerController(this, 0))
			PCm->bShowMouseCursor = true;   // 슬라이더를 마우스로 조절
		bPausedByMenu = !UGameplayStatics::IsGamePaused(this);
		if (bPausedByMenu)
			UGameplayStatics::SetGamePaused(this, true);
	}
	else
	{
		FTrainingInput::Save();
		if (APlayerController* PCm = UGameplayStatics::GetPlayerController(this, 0))
			PCm->bShowMouseCursor = bLobby;   // 로비가 열려 있으면 커서 유지
		if (bPausedByMenu)
			UGameplayStatics::SetGamePaused(this, false);
		bPausedByMenu = false;
	}
}

void ATrainingRangeManager::MenuMove(int32 Delta)
{
	MenuRow = (MenuRow + Delta + MenuRowCount) % MenuRowCount;
}

void ATrainingRangeManager::MenuAdjust(int32 Delta)
{
	if (!bMenuOpen || bCapturingKey)
		return;
	auto Step = [&](float& V, float Min, float Max, float Inc) { V = FMath::Clamp(FMath::RoundToFloat((V + Delta * Inc) / Inc) * Inc, Min, Max); };
	switch (MenuRow)
	{
	case 0: Step(FTrainingInput::General, 0.f, 100.f, 1.f); break;
	case 1: Step(FTrainingInput::Aim, 0.f, 100.f, 1.f); break;
	case 2: Step(FTrainingInput::Scope, 0.f, 100.f, 1.f); break;
	case 3: Step(FTrainingInput::Vertical, 0.5f, 2.f, 0.01f); break;
	default: break;
	}
}

void ATrainingRangeManager::MenuActivate()
{
	if (!bMenuOpen || bCapturingKey)
		return;
	if (MenuRow >= 4 && MenuRow < 4 + static_cast<int32>(ETrainingAction::Count))
	{
		// 새 키 입력 대기
		bCapturingKey = true;
		CaptureProc = MakeShared<FKeyCaptureProcessor>();
		const ETrainingAction Act = static_cast<ETrainingAction>(MenuRow - 4);
		CaptureProc->OnKey = [this, Act](const FKey& Key)
		{
			if (!bCapturingKey) return;
			// 처리기 해제는 이벤트 처리가 끝난 뒤(다음 틱)에 한다
			TWeakObjectPtr<ATrainingRangeManager> Weak(this);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak, Act, Key](float)
			{
				if (Weak.IsValid())
				{
					if (Key != EKeys::Escape)
						FTrainingInput::SetKey(Act, Key);
					Weak->EndKeyCapture();
					Weak->BindInput(); // 바뀐 키를 즉시 반영
				}
				return false;
			}));
			bCapturingKey = false; // 중복 입력 방지 (해제는 위 티커에서)
		};
		FSlateApplication::Get().RegisterInputPreProcessor(CaptureProc, 0);
		bCapturingKey = true;
	}
	else if (MenuRow == MenuRowCount - 1)
	{
		FTrainingInput::ResetDefaults();
		BindInput();
	}
}

void ATrainingRangeManager::EndKeyCapture()
{
	if (CaptureProc.IsValid() && FSlateApplication::IsInitialized())
		FSlateApplication::Get().UnregisterInputPreProcessor(CaptureProc);
	CaptureProc.Reset();
	bCapturingKey = false;
}

void ATrainingRangeManager::OnStartPressed()
{
	if (bLobby) return;
	if (bMenuOpen)
	{
		MenuActivate();
		return;
	}
	if (UGameplayStatics::IsGamePaused(this))
		return; // 일시정지 중에는 시작 키 무시
	StartSession(); // Ready/Running/Finished 어디서든 (재)시작
}

void ATrainingRangeManager::Check(const FString& Name, bool bOk, const FString& Detail)
{
	const FString Line = FString::Printf(TEXT("%s: %s %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *Name, *Detail);
	SelfTestReport += Line + TEXT("\n");
	UE_LOG(LogTemp, Warning, TEXT("[SelfTest] %s"), *Line);
}

void ATrainingRangeManager::RunSelfTest()
{
	SelfTestReport.Reset();

	// ---- 1. 난이도 ----
	SetDifficulty(ERangeDifficulty::Hard);
	Check(TEXT("Hard difficulty"), SessionDuration == 45.f && MagazineSize == 8 && Difficulty == ERangeDifficulty::Hard,
	      FString::Printf(TEXT("dur=%.0f mag=%d"), SessionDuration, MagazineSize));
	SetDifficulty(ERangeDifficulty::Easy);
	Check(TEXT("Easy difficulty"), SessionDuration == 60.f && MagazineSize == 15,
	      FString::Printf(TEXT("dur=%.0f mag=%d"), SessionDuration, MagazineSize));
	SetDifficulty(ERangeDifficulty::Normal);
	Check(TEXT("Normal difficulty"), MagazineSize == 10 && Targets.Num() == TargetDistances.Num() * TargetsPerRow,
	      FString::Printf(TEXT("mag=%d targets=%d"), MagazineSize, Targets.Num()));

	// 방향키 난이도 단계 이동: Normal -> Hard -> (끝에서 정지) -> Easy -> Normal
	SetDifficulty(ERangeDifficulty::Normal);
	StepDifficulty(+1);
	const bool bUpHard = Difficulty == ERangeDifficulty::Hard;
	StepDifficulty(+1);
	const bool bClampTop = Difficulty == ERangeDifficulty::Hard;
	StepDifficulty(-2);
	const bool bDownEasy = Difficulty == ERangeDifficulty::Easy;
	StepDifficulty(-1);
	const bool bClampBottom = Difficulty == ERangeDifficulty::Easy;
	SetDifficulty(ERangeDifficulty::Normal);
	Check(TEXT("Arrow-key difficulty step + clamp"), bUpHard && bClampTop && bDownEasy && bClampBottom,
	      FString::Printf(TEXT("up=%d clampTop=%d down=%d clampBottom=%d"), bUpHard, bClampTop, bDownEasy, bClampBottom));

	// ---- 2. 시작 ----
	StartSession();
	Check(TEXT("Start session"), State == ERangeState::Running && Ammo == MagazineSize && Score == 0 && !bShowHelp);

	// 일시정지 토글 (Running에서만 가능, 다시 누르면 재개)
	TogglePause();
	const bool bPausedOn = UGameplayStatics::IsGamePaused(this);
	TogglePause();
	const bool bPausedOff = !UGameplayStatics::IsGamePaused(this);
	Check(TEXT("Pause toggles"), bPausedOn && bPausedOff, FString::Printf(TEXT("on=%d off=%d"), bPausedOn, bPausedOff));

	// 고정(Static) 표적 하나 선택 (첫 줄)
	ATrainingTarget* T = Targets.Num() > 0 ? Targets[0].Get() : nullptr;
	if (!T)
	{
		Check(TEXT("Target exists"), false);
		FinishSelfTest();
		return;
	}

	// ---- 3. 라인트레이스(실제 사격 경로)가 표적 머리/몸통을 맞추는지 ----
	{
		UStaticMeshComponent* HeadC = T->GetHeadComp();
		const FVector HeadLoc = HeadC->GetComponentLocation();
		const FVector From = HeadLoc - GetActorForwardVector() * 300.f;
		FHitResult H;
		FCollisionQueryParams P;
		const bool bHit = GetWorld()->LineTraceSingleByChannel(H, From, HeadLoc + GetActorForwardVector() * 50.f, ECC_Visibility, P);
		Check(TEXT("Trace hits head component"), bHit && H.GetActor() == T && H.GetComponent() == HeadC,
		      bHit ? *GetNameSafe(H.GetComponent()) : TEXT("no hit"));
	}

	const int32 PopupsBefore = [&]() { TArray<AActor*> A; UGameplayStatics::GetAllActorsOfClass(this, ATrainingScorePopup::StaticClass(), A); return A.Num(); }();

	auto Shoot = [&](ATrainingTarget* Target, bool bHead)
	{
		// 실제 Fire와 같은 순서: 탄약 소모 -> 데미지 -> 결과 확인
		if (!TryConsumeAmmo())
			return false;
		FHitResult Hit;
		Hit.Component = bHead ? Target->GetHeadComp() : Cast<UStaticMeshComponent>(Target->GetRootComponent());
		Hit.HitObjectHandle = FActorInstanceHandle(Target);
		UGameplayStatics::ApplyPointDamage(Target, 1.f, FVector::ForwardVector, Hit, nullptr, this, UDamageType::StaticClass());
		ResolveShot();
		return true;
	};

	// ---- 4. 점수/콤보: 머리100(x1) + 몸50(x1) + 몸50 -> 3연속 x2 = 100 ----
	Shoot(T, true);
	Check(TEXT("Headshot score"), Score == 100 && Headshots == 1 && Hits == 1 && Streak == 1,
	      FString::Printf(TEXT("score=%d head=%d hits=%d streak=%d"), Score, Headshots, Hits, Streak));
	Shoot(T, false);
	Shoot(T, false);
	Check(TEXT("Combo x2 on 3rd hit"), Score == 250 && Streak == 3 && GetMultiplier() == 2,
	      FString::Printf(TEXT("score=%d streak=%d mult=%d"), Score, Streak, GetMultiplier()));

	TArray<AActor*> Popups;
	UGameplayStatics::GetAllActorsOfClass(this, ATrainingScorePopup::StaticClass(), Popups);
	Check(TEXT("Score popups spawned"), Popups.Num() - PopupsBefore == 3, FString::Printf(TEXT("%d new"), Popups.Num() - PopupsBefore));

	// ---- 5. 탄약/빗나감 ----
	Check(TEXT("Ammo consumed per shot"), Ammo == MagazineSize - 3 && Shots == 3,
	      FString::Printf(TEXT("ammo=%d shots=%d"), Ammo, Shots));
	TryConsumeAmmo(); // 빗나간 발사
	ResolveShot();
	Check(TEXT("Miss resets combo"), Streak == 0 && Shots == 4, FString::Printf(TEXT("streak=%d shots=%d"), Streak, Shots));

	// ---- 6. 탄창 소진 -> 클릭 -> 자동 재장전 ----
	while (Ammo > 0)
		TryConsumeAmmo();
	const bool bBlocked = !TryConsumeAmmo();
	Check(TEXT("Empty mag blocks fire + auto reload"), bBlocked && bReloading, FString::Printf(TEXT("blocked=%d reloading=%d"), bBlocked, bReloading));
	const bool bBlockedWhileReload = !TryConsumeAmmo();
	Check(TEXT("Fire blocked while reloading"), bBlockedWhileReload);

	// ---- 7. 재장전 완료 / 정확도 / 등급은 지연 후 확인 ----
	Hits = 20; Shots = 20;
	Check(TEXT("Grade S"), GetGrade() == TEXT("S"), GetGrade());
	Hits = 15; Shots = 20;
	Check(TEXT("Grade A (75%)"), GetGrade() == TEXT("A"), GetGrade());
	Hits = 5; Shots = 20;
	Check(TEXT("Grade C (25%)"), GetGrade() == TEXT("C"), GetGrade());

	// 황금 표적 존재 + 점수 3배 설정
	int32 GoldenCount = 0;
	for (ATrainingTarget* Tg : Targets)
		if (Tg && Tg->IsGolden() && Tg->BodyPoints == 150 && Tg->HeadPoints == 300)
			++GoldenCount;
	Check(TEXT("One golden target (x3)"), GoldenCount == 1, FString::Printf(TEXT("%d"), GoldenCount));

	GetWorldTimerManager().SetTimer(SelfTestTimer, this, &ATrainingRangeManager::FinishSelfTest, ReloadTime + 0.3f, false);
}

void ATrainingRangeManager::FinishSelfTest()
{
	Check(TEXT("Reload completes"), !bReloading && Ammo == MagazineSize, FString::Printf(TEXT("reloading=%d ammo=%d"), bReloading, Ammo));
	// 황금 표적 시간 보너스: 팝업 표적이라 숨겨져 있을 수 있으므로 고정 모드로 바꿔서 맞힌다
	{
		ATrainingTarget* Gold = nullptr;
		for (ATrainingTarget* Tg : Targets)
			if (Tg && Tg->IsGolden())
				Gold = Tg;
		if (Gold)
		{
			Gold->Setup(ETargetMode::Static, 0.f, 1.f, 1.f);
			const float Before = TimeLeft;
			const int32 ScoreBefore = Score;
			Streak = 0;
			if (TryConsumeAmmo())
			{
				FHitResult Hit;
				Hit.Component = Gold->GetHeadComp();
				Hit.HitObjectHandle = FActorInstanceHandle(Gold);
				UGameplayStatics::ApplyPointDamage(Gold, 1.f, FVector::ForwardVector, Hit, nullptr, this, UDamageType::StaticClass());
				ResolveShot();
			}
			Check(TEXT("Golden hit adds time"), FMath::IsNearlyEqual(TimeLeft - Before, GoldenTimeBonus, 0.1f),
			      FString::Printf(TEXT("+%.2fs"), TimeLeft - Before));
			Check(TEXT("Golden headshot = 300"), Score - ScoreBefore == 300, FString::Printf(TEXT("+%d"), Score - ScoreBefore));
		}
		else
			Check(TEXT("Golden target found"), false);
	}

	// 미끼 표적: 감점 -100, 콤보 끊김, 명중 수 불변
	{
		ATrainingTarget* Decoy = nullptr;
		int32 DecoyCount = 0;
		for (ATrainingTarget* Tg : Targets)
			if (Tg && Tg->IsDecoy())
			{
				Decoy = Tg;
				++DecoyCount;
			}
		Check(TEXT("One decoy target"), DecoyCount == 1, FString::Printf(TEXT("%d"), DecoyCount));
		if (Decoy)
		{
			Decoy->Setup(ETargetMode::Static, 0.f, 1.f, 1.f);
			Score = 500;
			Streak = 5;
			const int32 HitsBefore = Hits;
			if (TryConsumeAmmo())
			{
				FHitResult Hit;
				Hit.Component = Cast<UStaticMeshComponent>(Decoy->GetRootComponent());
				Hit.HitObjectHandle = FActorInstanceHandle(Decoy);
				UGameplayStatics::ApplyPointDamage(Decoy, 1.f, FVector::ForwardVector, Hit, nullptr, this, UDamageType::StaticClass());
				ResolveShot();
			}
			Check(TEXT("Decoy hit: -100, combo reset, hits unchanged"),
			      Score == 400 && Streak == 0 && Hits == HitsBefore,
			      FString::Printf(TEXT("score=%d streak=%d hits=%d/%d"), Score, Streak, Hits, HitsBefore));
		}
	}

	ResetSession(); // 테스트 후 깨끗한 Ready 상태로
	int32 Fails = 0;
	TArray<FString> Lines;
	SelfTestReport.ParseIntoArrayLines(Lines);
	for (const FString& L : Lines)
		if (L.StartsWith(TEXT("FAIL")))
			++Fails;
	SelfTestReport += FString::Printf(TEXT("DONE: %d lines, %d FAIL\n"), Lines.Num(), Fails);
	UE_LOG(LogTemp, Warning, TEXT("[SelfTest] DONE: %d lines, %d FAIL"), Lines.Num(), Fails);
}

void ATrainingRangeManager::BuildRangeDecor()
{
	const float MaxDist = TargetDistances.Num() > 0 ? FMath::Max(TargetDistances) : 1000.f;
	const float HalfWidth = (TargetsPerRow - 1) * 0.5f * RowSpacing + 400.f;

	// 거리 표지판: 각 줄 왼쪽 끝에서 플레이어를 바라봄
	for (float Dist : TargetDistances)
	{
		UTextRenderComponent* Sign = NewObject<UTextRenderComponent>(this);
		Sign->SetupAttachment(GetRootComponent());
		Sign->RegisterComponent();
		Sign->SetWorldSize(90.f);
		Sign->SetHorizontalAlignment(EHTA_Center);
		Sign->SetTextRenderColor(FColor(255, 220, 80));
		Sign->SetText(FText::FromString(FString::Printf(TEXT("%dm"), FMath::RoundToInt(Dist / 100.f))));
		Sign->SetRelativeLocation(FVector(Dist, -HalfWidth, 150.f));
		Sign->SetRelativeRotation(FRotator(0.f, 180.f, 0.f)); // 사격 방향(+X)의 반대로 향함 = 플레이어 쪽
	}

	// 바닥 라인: 사격선(시안, 매니저 위치)과 각 표적 줄 앞의 거리선(호박색)
	{
		UStaticMesh* LineCube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UMaterialInterface* LineMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Training/M_TrainingTarget.M_TrainingTarget"));
		auto AddLine = [&](float X, const FLinearColor& Color)
		{
			if (!LineCube) return;
			UStaticMeshComponent* L = NewObject<UStaticMeshComponent>(this);
			L->SetStaticMesh(LineCube);
			L->SetupAttachment(GetRootComponent());
			L->RegisterComponent();
			L->SetRelativeLocation(FVector(X, 0.f, 2.f));
			L->SetRelativeScale3D(FVector(0.08f, HalfWidth * 2.f / 100.f, 0.02f));
			L->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			L->SetCastShadow(false);
			if (LineMat)
			{
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(LineMat, this);
				MID->SetVectorParameterValue(TEXT("Color"), Color);
				L->SetMaterial(0, MID);
			}
		};
		AddLine(0.f, FLinearColor(0.1f, 0.7f, 1.f));            // 사격선
		for (float Dist : TargetDistances)
			AddLine(Dist - 150.f, FLinearColor(1.f, 0.55f, 0.05f)); // 거리선
	}

	// 뒷벽
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Training/M_TrainingTarget.M_TrainingTarget"));
	if (Cube)
	{
		UStaticMeshComponent* Wall = NewObject<UStaticMeshComponent>(this);
		Wall->SetStaticMesh(Cube);
		Wall->SetupAttachment(GetRootComponent());
		Wall->RegisterComponent();
		Wall->SetRelativeLocation(FVector(MaxDist + 300.f, 0.f, 300.f));
		Wall->SetRelativeScale3D(FVector(0.5f, HalfWidth * 2.f / 100.f, 6.f));
		if (Mat)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.03f, 0.04f, 0.06f));
			Wall->SetMaterial(0, MID);
		}
	}
}

void ATrainingRangeManager::PlayBeep(float Freq, float Duration, float Volume)
{
	constexpr int32 SampleRate = 22050;
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	if (!Wave)
		return;
	Wave->SetSampleRate(SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = Duration;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;

	const int32 NumSamples = FMath::Max(1, static_cast<int32>(SampleRate * Duration));
	TArray<uint8> Pcm;
	Pcm.SetNumUninitialized(NumSamples * sizeof(int16));
	int16* Out = reinterpret_cast<int16*>(Pcm.GetData());
	for (int32 i = 0; i < NumSamples; ++i)
	{
		const float T = static_cast<float>(i) / SampleRate;
		const float Env = 1.f - static_cast<float>(i) / NumSamples; // 선형 감쇠
		Out[i] = static_cast<int16>(32767.f * Volume * Env * FMath::Sin(2.f * PI * Freq * T));
	}
	Wave->QueueAudio(Pcm.GetData(), Pcm.Num());

	KeepAlive.Add(Wave);
	if (KeepAlive.Num() > 16)
		KeepAlive.RemoveAt(0, KeepAlive.Num() - 16);

	UGameplayStatics::PlaySound2D(this, Wave);
}

void ATrainingRangeManager::LoadBest()
{
	if (UTrainingSaveGame* Save = Cast<UTrainingSaveGame>(
		UGameplayStatics::LoadGameFromSlot(UTrainingSaveGame::SlotName, 0)))
	{
		BestByDifficulty = Save->BestScores;
		BestByDifficulty.SetNumZeroed(3);
	}
	BestScore = BestByDifficulty[static_cast<int32>(Difficulty)];
}

void ATrainingRangeManager::SaveBest()
{
	UTrainingSaveGame* Save = Cast<UTrainingSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UTrainingSaveGame::StaticClass()));
	if (Save)
	{
		Save->BestScores = BestByDifficulty;
		UGameplayStatics::SaveGameToSlot(Save, UTrainingSaveGame::SlotName, 0);
	}
}

void ATrainingRangeManager::SpawnTextPopup(const FVector& Where, const FString& Text, const FColor& Color)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ATrainingScorePopup* P = GetWorld()->SpawnActor<ATrainingScorePopup>(Where, FRotator::ZeroRotator, Params))
		P->Init(Text, Color);
}

void ATrainingRangeManager::SpawnPopup(const FVector& Where, int32 Points, bool bHead)
{
	SpawnTextPopup(Where,
	               bHead ? FString::Printf(TEXT("HEADSHOT +%d"), Points) : FString::Printf(TEXT("+%d"), Points),
	               bHead ? FColor::Red : FColor::Yellow);
}

void ATrainingRangeManager::SetDifficulty(ERangeDifficulty NewDifficulty)
{
	if (State == ERangeState::Running)
		return; // 진행 중에는 변경 불가

	Difficulty = NewDifficulty;
	switch (Difficulty)
	{
	case ERangeDifficulty::Easy:   SessionDuration = 60.f; SpeedMul = 0.7f; PopUpMul = 1.5f; MagazineSize = 15; break;
	case ERangeDifficulty::Normal: SessionDuration = 60.f; SpeedMul = 1.0f; PopUpMul = 1.0f; MagazineSize = 10; break;
	case ERangeDifficulty::Hard:   SessionDuration = 45.f; SpeedMul = 1.5f; PopUpMul = 0.7f; MagazineSize = 8;  break;
	}
	ResetSession(); // 표적을 새 설정으로 다시 스폰하고 Ready로
	BestScore = BestByDifficulty[static_cast<int32>(Difficulty)];
}

void ATrainingRangeManager::StepDifficulty(int32 Delta)
{
	const int32 Next = FMath::Clamp(static_cast<int32>(Difficulty) + Delta, 0, 2);
	if (Next != static_cast<int32>(Difficulty))
		SetDifficulty(static_cast<ERangeDifficulty>(Next));
}

FString ATrainingRangeManager::GetDifficultyName() const
{
	switch (Difficulty)
	{
	case ERangeDifficulty::Easy: return TEXT("EASY");
	case ERangeDifficulty::Hard: return TEXT("HARD");
	default:                     return TEXT("NORMAL");
	}
}

FString ATrainingRangeManager::GetGrade() const
{
	const float Acc = GetAccuracy();
	if (Acc >= 90.f && Hits >= 20) return TEXT("S");
	if (Acc >= 75.f) return TEXT("A");
	if (Acc >= 50.f) return TEXT("B");
	return TEXT("C");
}

void ATrainingRangeManager::OnReloadPressed()
{
	StartReload();
}

void ATrainingRangeManager::TogglePause()
{
	if (bMenuOpen)
		return;
	const bool bPaused = UGameplayStatics::IsGamePaused(this);
	if (!bPaused && State != ERangeState::Running)
		return; // 훈련 중이 아닐 때는 일시정지하지 않는다
	UGameplayStatics::SetGamePaused(this, !bPaused);
}

void ATrainingRangeManager::StartReload()
{
	if (bReloading || Ammo >= MagazineSize)
		return;
	bReloading = true;
	PlayBeep(300.f, 0.12f);
	if (USoundBase* RS = LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/snd_imp/Reload.Reload")))
		UGameplayStatics::PlaySound2D(this, RS, 1.f, FMath::Clamp(2.4f / FMath::Max(ReloadTime, 0.5f) * 0.45f + 0.55f, 0.7f, 1.3f));
	ReloadEndTime = GetWorld()->GetTimeSeconds() + ReloadTime;
}

bool ATrainingRangeManager::TryConsumeAmmo()
{
	if (State != ERangeState::Running && !bCombatMode)
		return true; // 연습 사격: 탄약 무제한, 통계 없음
	if (bReloading)
		return false;
	if (Ammo <= 0)
	{
		PlayBeep(180.f, 0.05f, 0.4f); // 빈 탄창 클릭음
		StartReload(); // 빈 탄창이면 자동 재장전
		return false;
	}
	--Ammo;
	++Shots;
	bShotHit = false;
	return true;
}

void ATrainingRangeManager::ResolveShot()
{
	if (State == ERangeState::Running && !bShotHit)
		Streak = 0;
}

void ATrainingRangeManager::SpawnTargets()
{
	ClearTargets();

	UWorld* World = GetWorld();
	const FTransform Base = GetActorTransform();

	for (int32 Row = 0; Row < TargetDistances.Num(); ++Row)
	{
		// 앞줄=고정, 가운데=좌우 이동, 뒷줄=튀어나옴
		const ETargetMode Mode = (Row % 3 == 0) ? ETargetMode::Static
		                       : (Row % 3 == 1) ? ETargetMode::Strafe : ETargetMode::PopUp;

		for (int32 i = 0; i < TargetsPerRow; ++i)
		{
			const float Y = (i - (TargetsPerRow - 1) * 0.5f) * RowSpacing;
			const FVector Loc = Base.TransformPosition(FVector(TargetDistances[Row], Y, 70.f));
			// 표적은 매니저 쪽(-X)을 바라본다
			const FRotator Rot = (-GetActorForwardVector()).Rotation();

			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ATrainingTarget* T = World->SpawnActor<ATrainingTarget>(Loc, Rot, Params))
			{
				T->Setup(Mode, RowSpacing * 0.4f, FMath::FRandRange(1.f, 2.f) * SpeedMul, FMath::FRandRange(1.5f, 3.f) * PopUpMul);
				T->OnTargetHit.BindUObject(this, &ATrainingRangeManager::HandleTargetHit);
				// 가운데 줄(이동) 맨 왼쪽은 미끼 표적 (쏘면 감점)
				if (Mode == ETargetMode::Strafe && i == 0)
					T->MakeDecoy();
				// 맨 뒷줄(팝업) 가운데 표적은 황금 표적
				if (Row == TargetDistances.Num() - 1 && i == TargetsPerRow / 2)
					T->MakeGolden();
				Targets.Add(T);
			}
		}
	}
}

void ATrainingRangeManager::ClearTargets()
{
	for (ATrainingTarget* T : Targets)
	{
		if (IsValid(T))
			T->Destroy();
	}
	Targets.Reset();
}

void ATrainingRangeManager::StartSession()
{
	Score = Shots = Hits = Headshots = 0;
	Streak = BestStreak = 0;
	Ammo = MagazineSize;
	bReloading = false;
	TimeLeft = bCombatMode ? CombatDuration : SessionDuration;
	PlayerHP = MaxPlayerHP; bPlayerDied = false; BotKills = 0; KillFeed.Reset(); DamageTaken = 0.f; LastDamageTime = -100.f;
	ClearBots();
	BotSpawnTimer = 2.f;   // 시작 2초 뒤부터 봇 등장
	if (bCombatMode && Arena)
	{
		ClearTargets();
		TeleportPlayer(Arena->GetPlayerStart(), Arena->GetPlayerStartRot());
		Arena->SpawnWeaponPickups();
	}
	else
		SpawnTargets(); // 표적 위상/상태 초기화
	State = ERangeState::Running;
	bShowHelp = false;
}

void ATrainingRangeManager::ResetSession()
{
	State = ERangeState::Ready;
	Score = Shots = Hits = Headshots = 0;
	Streak = BestStreak = 0;
	Ammo = MagazineSize;
	bReloading = false;
	TimeLeft = SessionDuration;
	PlayerHP = MaxPlayerHP; bPlayerDied = false; BotKills = 0; KillFeed.Reset(); DamageTaken = 0.f;
	ClearBots();
	if (bCombatMode) ClearTargets(); else SpawnTargets();
}

void ATrainingRangeManager::TeleportPlayer(const FVector& Loc, const FRotator& Rot)
{
	if (APawn* P = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		P->SetActorLocation(Loc, false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* C = P->GetController()) C->SetControlRotation(Rot);
	}
}

void ATrainingRangeManager::ApplyWeapon(int32 Mag, float ReloadSec, int32 AmmoNow)
{
	MagazineSize = Mag;
	ReloadTime = ReloadSec;
	Ammo = FMath::Clamp(AmmoNow, 0, Mag);
	bReloading = false;
}

void ATrainingRangeManager::ToggleCombat()
{
	if (bLobby) return;
	if (bMenuOpen || UGameplayStatics::IsGamePaused(this) || !Arena) return;
	APawn* P = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!bCombatMode)
	{
		if (P) { ReturnLoc = P->GetActorLocation(); ReturnRot = P->GetControlRotation(); }
		bCombatMode = true;
		StartSession();   // 교전 맵으로 이동하며 바로 시작
	}
	else
	{
		bCombatMode = false;
		Arena->ClearWeaponPickups();
		ResetSession();
		TeleportPlayer(ReturnLoc, ReturnRot);
	}
}

void ATrainingRangeManager::HandleTargetHit(ATrainingTarget* Target, int32 Points)
{
	if (State != ERangeState::Running)
		return;

	// 미끼 표적: 감점, 콤보 끊김, 명중으로 치지 않음
	if (Target && Target->IsDecoy())
	{
		Score = FMath::Max(0, Score + Points);
		Streak = 0;
		PlayBeep(150.f, 0.15f);
		SpawnTextPopup(Target->GetActorLocation() + FVector(0.f, 0.f, 130.f),
		               FString::Printf(TEXT("DECOY %d"), Points), FColor(80, 140, 255));
		return;
	}

	const bool bHead = Target && Points >= Target->HeadPoints;
	bShotHit = true;
	++Hits;
	++Streak;
	BestStreak = FMath::Max(BestStreak, Streak);
	const int32 Gained = Points * GetMultiplier();
	Score += Gained;
	PlayBeep(bHead ? 1400.f : 900.f, 0.08f);
	if (Target)
		SpawnPopup(Target->GetActorLocation() + FVector(0.f, 0.f, 130.f), Gained, bHead);

	// 황금 표적: 시간 보너스
	if (Target && Target->IsGolden())
	{
		TimeLeft += GoldenTimeBonus;
		SpawnTextPopup(Target->GetActorLocation() + FVector(0.f, 0.f, 190.f),
		               FString::Printf(TEXT("TIME +%.0fs"), GoldenTimeBonus), FColor::Cyan);
	}
	if (bHead)
		++Headshots;
	LastHitTime = GetWorld()->GetTimeSeconds();
	bLastHitHead = bHead;
	LastHitPoints = Gained;
}

void ATrainingRangeManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bDebugCombat && !bCombatMode && GetWorld()->GetTimeSeconds() > 1.f) ToggleCombat();
	if (bDebugAutoStart && State == ERangeState::Ready && GetWorld()->GetTimeSeconds() > 1.f)
		StartSession();

	if (bReloading && GetWorld()->GetTimeSeconds() >= ReloadEndTime)
	{
		bReloading = false;
		Ammo = MagazineSize;
		PlayBeep(600.f, 0.1f);
	}

	if (State != ERangeState::Running)
		return;

	TimeLeft -= DeltaTime;
	if (TimeLeft <= 0.f)
	{
		TimeLeft = 0.f;
		State = ERangeState::Finished;
		BestScore = FMath::Max(BestScore, Score);
		BestByDifficulty[static_cast<int32>(Difficulty)] = BestScore;
		SaveBest();
		PlayBeep(520.f, 0.25f);
		RecentScores.Add(Score);
		if (RecentScores.Num() > 5)
			RecentScores.RemoveAt(0);
		for (ATrainingTarget* T : Targets)
		{
			if (IsValid(T))
				T->Deactivate();
		}
		for (ATrainingBot* B : Bots)
		{
			if (IsValid(B))
				B->Deactivate();
		}
		return;
	}

	// ---- AI 봇: 유지/리스폰, 체력 자연 회복 ----
	Bots.RemoveAll([](const TObjectPtr<ATrainingBot>& B) { return !IsValid(B) || !B->IsAlive(); });
	if (bBotsEnabled && Bots.Num() < DesiredBots())
	{
		BotSpawnTimer -= DeltaTime;
		if (BotSpawnTimer <= 0.f)
		{
			SpawnBot();
			BotSpawnTimer = bCombatMode ? 2.5f : BotRespawnDelay;
		}
	}
	if (bDebugHitbox)
	{
		DbgHit.Reset();
		for (ATrainingBot* B : Bots)
		{
			if (!IsValid(B) || !B->IsAlive()) continue;
			const FVector O = B->GetActorLocation();
			const float Z[5] = { 85.f, 60.f, 25.f, -20.f, -65.f };   // 머리 위쪽부터 발까지 (액터 원점 기준)
			for (int32 i = 0; i < 5; ++i)
			{
				FHitResult H;
				FCollisionQueryParams Q; Q.bReturnPhysicalMaterial = false;
				const FVector From = O + FVector(400.f, 0.f, Z[i]), To = O + FVector(0.f, 0.f, Z[i]);
				const bool b = GetWorld()->LineTraceSingleByChannel(H, From, To, ECC_Visibility, Q);
				DbgHit += FString::Printf(TEXT("z%+.0f=%s  "), Z[i], b && H.GetComponent() ? *H.GetComponent()->GetName() : TEXT("-"));
			}
			DbgHit += FString::Printf(TEXT("| ActorZ=%.0f scale=%.2f"), O.Z, B->GetActorScale3D().X);
			break;
		}
	}
	if (bDebugKillFeed && State == ERangeState::Running)
	{
		DebugKillT += DeltaTime;
		if (DebugKillT > 1.5f)
		{
			DebugKillT = 0.f;
			for (ATrainingBot* B : Bots)
				if (IsValid(B) && B->IsAlive()) { UGameplayStatics::ApplyDamage(B, 99.f, nullptr, nullptr, UDamageType::StaticClass()); break; }
		}
	}
	if (bCombatMode && Arena && State == ERangeState::Running)
		if (APawn* PP = UGameplayStatics::GetPlayerPawn(this, 0))
			if (Arena->TickHealthPacks(DeltaTime, PP->GetActorLocation(), PlayerHP < MaxPlayerHP - 1.f))
				PlayerHP = FMath::Min(MaxPlayerHP, PlayerHP + 40.f);
	if (PlayerHP < MaxPlayerHP && GetWorld()->GetTimeSeconds() - LastDamageTime > 6.f)
		PlayerHP = FMath::Min(MaxPlayerHP, PlayerHP + 4.f * DeltaTime);
}

int32 ATrainingRangeManager::DesiredBots() const
{
	if (bCombatMode)   // 교전 맵: 쉬움 2 / 보통 3 / 어려움 4 + 시간이 지나면 최대 +2
		return 2 + static_cast<int32>(Difficulty) + FMath::Clamp(static_cast<int32>((CombatDuration - TimeLeft) / 70.f), 0, 2);
	return 1 + static_cast<int32>(Difficulty);   // 쉬움 1 / 보통 2 / 어려움 3
}

void ATrainingRangeManager::SpawnBot()
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player) return;
	// 플레이어 앞쪽 먼 곳 좌우 임의 위치에서 등장
	const FVector Fwd = GetActorForwardVector(), Right = GetActorRightVector();
	FVector Loc = GetActorLocation() + Fwd * FMath::FRandRange(4200.f, 5200.f) + Right * FMath::FRandRange(-1400.f, 1400.f) + FVector(0.f, 0.f, 75.f);
	if (bCombatMode && Arena)
		Loc = Arena->PickBotSpawn(Player->GetActorLocation());
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator SpawnRot = bCombatMode ? (Player->GetActorLocation() - Loc).Rotation() : (-Fwd).Rotation();
	if (ATrainingBot* B = GetWorld()->SpawnActor<ATrainingBot>(Loc, SpawnRot, Params))
	{
		B->Setup(static_cast<int32>(Difficulty));
		if (bCombatMode)
		{
			B->PreferredDistance = FMath::FRandRange(1200.f, 2800.f);
			// 시간이 지날수록 특수 봇 비율이 늘어난다
			const float Elapsed = CombatDuration - TimeLeft;
			const float R = FMath::FRand();
			const float PRush = 0.15f + FMath::Min(0.15f, Elapsed / 800.f), PHeavy = Elapsed > 45.f ? 0.12f + FMath::Min(0.1f, Elapsed / 1200.f) : 0.f;
			if (R < PHeavy) B->SetVariant(2);
			else if (R < PHeavy + PRush) B->SetVariant(1);
		}
		B->OnKilled.BindUObject(this, &ATrainingRangeManager::HandleBotKilled);
		B->OnShotPlayer.BindUObject(this, &ATrainingRangeManager::HandleBotShot);
		Bots.Add(B);
	}
}

void ATrainingRangeManager::ClearBots()
{
	for (ATrainingBot* B : Bots)
		if (IsValid(B)) B->Destroy();
	Bots.Reset();
}

void ATrainingRangeManager::HandleBotKilled(ATrainingBot* Bot, bool bHeadshot)
{
	if (State != ERangeState::Running) return;
	const int32 VarMul = Bot ? (Bot->GetVariant() == 2 ? 3 : (Bot->GetVariant() == 1 ? 1 : 1)) : 1;
	const int32 Pts = BotKillScore * VarMul * (bHeadshot ? 2 : 1);
	Score += Pts;
	++BotKills;
	PlayBeep(1100.f, 0.12f);
	if (Bot)
		SpawnTextPopup(Bot->GetActorLocation() + FVector(0.f, 0.f, 170.f),
		               FString::Printf(TEXT("%s +%d"), bHeadshot ? TEXT("BOT HEADSHOT") : TEXT("BOT DOWN"), Pts), FColor(255, 120, 60));
	LastHitTime = GetWorld()->GetTimeSeconds();
	bLastHitHead = bHeadshot;
	LastHitPoints = Pts;
	{
		FKillEntry E;
		const APawn* PP = UGameplayStatics::GetPlayerPawn(this, 0);
		const int32 Meters = (Bot && PP) ? FMath::RoundToInt(FVector::Dist(Bot->GetActorLocation(), PP->GetActorLocation()) / 100.f) : 0;
		const TCHAR* Kind = (Bot && Bot->GetVariant() == 1) ? TEXT("RUSHER") : ((Bot && Bot->GetVariant() == 2) ? TEXT("HEAVY") : TEXT("BOT"));
		E.Text = FString::Printf(TEXT("%s  %dm"), Kind, Meters);
		E.Time = LastHitTime; E.bHead = bHeadshot; E.Pts = Pts;
		KillFeed.Insert(E, 0);
		if (KillFeed.Num() > 5) KillFeed.SetNum(5);
	}
}

void ATrainingRangeManager::HandleBotShot(ATrainingBot* Bot, float Damage)
{
	if (Bot) { LastAttackerLoc = Bot->GetActorLocation(); LastAttackerTime = GetWorld()->GetTimeSeconds(); }
	DamagePlayer(Damage);
}

void ATrainingRangeManager::DamagePlayer(float Amount)
{
	if (State != ERangeState::Running || bPlayerDied) return;
	DamageTaken += FMath::Min(Amount, PlayerHP);
	PlayerHP = FMath::Max(0.f, PlayerHP - Amount);
	LastDamageTime = GetWorld()->GetTimeSeconds();
	Streak = 0;                    // 맞으면 콤보 끊김
	PlayBeep(220.f, 0.12f, 0.6f);
	if (PlayerHP <= 0.f)
	{
		bPlayerDied = true;
		TimeLeft = 0.f;            // 다음 프레임에 종료 처리
	}
}


// ======================= 로비 =======================

void ATrainingRangeManager::OpenLobby()
{
	if (bLobby) return;
	if (bCombatMode)   // 교전 중이면 훈련장으로 복귀시킨 뒤 로비를 연다
	{
		bCombatMode = false;
		if (Arena) Arena->ClearWeaponPickups();
		ResetSession();
		TeleportPlayer(ReturnLoc, ReturnRot);
	}
	bLobby = true;
	bLobbyActive = true;
	LobbyHover = -1;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->bShowMouseCursor = true;
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
	}
}

void ATrainingRangeManager::CloseLobby(bool bCombat)
{
	if (!bLobby) return;
	bLobby = false;
	bLobbyActive = false;
	LobbyHover = -1;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->bShowMouseCursor = false;
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
	}
	if (LobbyPick.Num() >= 2)
		if (ATPSPlayer* P = Cast<ATPSPlayer>(UGameplayStatics::GetPlayerPawn(this, 0)))
			P->SetLoadout(LobbyPick[0], LobbyPick[1]);
	if (bCombat)
		ToggleCombat();
}

void ATrainingRangeManager::OnLobbyClick()
{
	if (!bLobby) return;
	if (LobbyHover >= 0 && LobbyHover <= 2)
	{
		if (LobbyPick.Contains(LobbyHover)) LobbyPick.Remove(LobbyHover);
		else
		{
			if (LobbyPick.Num() >= 2) LobbyPick.RemoveAt(0);   // 가장 먼저 고른 것을 교체
			LobbyPick.Add(LobbyHover);
		}
		PlayBeep(800.f, 0.05f);
	}
	else if ((LobbyHover == 3 || LobbyHover == 4) && LobbyPick.Num() == 2)
	{
		PlayBeep(1100.f, 0.1f);
		CloseLobby(LobbyHover == 3);
	}
}
