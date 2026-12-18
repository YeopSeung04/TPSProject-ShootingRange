#include "TrainingBot.h"

#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "TPSPlayer.h"
#include "Components/PointLightComponent.h"
#include "Sound/SoundBase.h"
#include "DrawDebugHelpers.h"
#include "Engine/DamageEvents.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ATrainingBot::ATrainingBot()
{
	PrimaryActorTick.bCanEverTick = true;

	// 루트(스케일 1) 아래에 보이지 않는 피격 판정 상자 + 실제 캐릭터(마네킹) 메시
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Root);
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(Root);
	MuzzleLight->SetIntensity(0.f);
	MuzzleLight->SetLightColor(FLinearColor(1.f, 0.7f, 0.3f));
	MuzzleLight->SetAttenuationRadius(700.f);
	MuzzleLight->SetCastShadows(false);
	Mesh->SetupAttachment(Root);
	Gun = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Gun"));
	Gun->SetupAttachment(Mesh, TEXT("HandGrip_R"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sph(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Rifle(TEXT("/Game/Weapons/guns_imp/AR.AR"));
	if (Cyl.Succeeded())
	{
		Body->SetStaticMesh(Cyl.Object);
		Body->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.2f));          // 지름 60, 높이 120 (발 -75 ~ 45)
		Body->SetRelativeLocation(FVector(0.f, 0.f, -15.f));
	}
	if (Sph.Succeeded())
	{
		Head->SetStaticMesh(Sph.Object);
		Head->SetRelativeLocation(FVector(0.f, 0.f, 62.f));
		Head->SetRelativeScale3D(FVector(0.36f));                      // 지름 36
	}
	if (Manny.Succeeded())
	{
		Mesh->SetSkeletalMesh(Manny.Object);
		Mesh->SetRelativeLocation(FVector(0.f, 0.f, -75.f));
		Mesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));          // 마네킹은 +Y를 보고 있음 → +X로
		Mesh->SetRelativeScale3D(FVector(0.85f));                       // 키 약 150cm
	}
	if (Rifle.Succeeded())
		Gun->SetStaticMesh(Rifle.Object);
	// 판정 상자는 보이지 않지만 충돌(사격 판정)은 유지. 머리 = 헤드샷
	Body->SetVisibility(false);
	Head->SetVisibility(false);
	for (UStaticMeshComponent* C : { Body.Get(), Head.Get() })
		C->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Gun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATrainingBot::BeginPlay()
{
	Super::BeginPlay();
	// 마네킹 재질: 0 = 머리/다리, 1 = 몸통. "Paint Tint"로 색을 바꾼다.
	HeadMat = Mesh->CreateAndSetMaterialInstanceDynamic(0);
	BodyMat = Mesh->CreateAndSetMaterialInstanceDynamic(1);
	if (BodyMat) BodyMat->SetVectorParameterValue(TEXT("Paint Tint"), BodyCol);
	if (HeadMat) HeadMat->SetVectorParameterValue(TEXT("Paint Tint"), HeadCol);
	// 손에 든 총: 플레이어의 AR과 같은 쥐는 자세
	{
		const ATPSPlayer::FGunStats& S = ATPSPlayer::StatsOf(2);
		const FTransform Pre = FTransform(FQuat::Identity, -S.Pivot) * FTransform(FRotator(0.f, 90.f, 0.f).Quaternion(), FVector::ZeroVector, FVector(S.Scale));
		const FTransform Rel = Pre * FTransform(FRotator(20.f, -8.f, 10.f).Quaternion(), FVector::ZeroVector);
		Gun->SetRelativeTransform(Rel);
	}
	// 애니메이션: 단일 노드(시퀀스 직접 재생)
	auto Load = [](const TCHAR* P) { return LoadObject<UAnimSequence>(nullptr, P); };
	AnimIdle = Load(TEXT("/Game/Characters/Mannequins/Anims/Rifle/MF_Rifle_Idle_ADS.MF_Rifle_Idle_ADS"));
	AnimFwd = Load(TEXT("/Game/Characters/Mannequins/Anims/Rifle/Jog/MF_Rifle_Jog_Fwd.MF_Rifle_Jog_Fwd"));
	AnimBwd = Load(TEXT("/Game/Characters/Mannequins/Anims/Rifle/Jog/MF_Rifle_Jog_Bwd.MF_Rifle_Jog_Bwd"));
	AnimLeft = Load(TEXT("/Game/Characters/Mannequins/Anims/Rifle/Jog/MF_Rifle_Jog_Left.MF_Rifle_Jog_Left"));
	AnimRight = Load(TEXT("/Game/Characters/Mannequins/Anims/Rifle/Jog/MF_Rifle_Jog_Right.MF_Rifle_Jog_Right"));
	for (const TCHAR* P : { TEXT("Front_Lgt_01"), TEXT("Front_Lgt_02"), TEXT("Front_Lgt_03"), TEXT("Front_Lgt_04"), TEXT("Front_Med_01") })
		if (UAnimSequence* A = Load(*FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_%s.MM_HitReact_%s"), P, P)))
			HitAnims.Add(A);
	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	if (AnimIdle) { Mesh->PlayAnimation(AnimIdle, true); CurAnim = AnimIdle; }
	HP = MaxHP;
	FireTimer = FMath::FRandRange(1.2f, 2.5f);   // 시작하자마자 쏘지 않게
	StrafeDir = FMath::RandBool() ? 1.f : -1.f;
	SetActorScale3D(FVector(0.01f));   // 등장 연출 시작
}

void ATrainingBot::Setup(int32 Difficulty)
{
	Difficulty = FMath::Clamp(Difficulty, 0, 2);
	const float Interval[3] = { 2.2f, 1.6f, 1.1f };
	const float Acc[3] = { 0.30f, 0.42f, 0.55f };
	const float Speed[3] = { 200.f, 260.f, 330.f };
	FireInterval = Interval[Difficulty];
	Accuracy = Acc[Difficulty];
	MoveSpeed = Speed[Difficulty];
}

void ATrainingBot::SetVariant(int32 V)
{
	Variant = V;
	if (V == 1)   // 돌격병: 약하고 빠르며 가까이 붙는다
	{
		MaxHP = 2; MoveSpeed *= 1.5f; Damage = 5.f; FireInterval *= 0.7f; PreferredDistance = 550.f;
		BodyCol = FLinearColor(0.95f, 0.5f, 0.04f); HeadCol = FLinearColor(0.35f, 0.2f, 0.02f);
	}
	else if (V == 2)   // 중장갑: 느리고 단단하며 한 방이 아프다
	{
		MaxHP = 6; MoveSpeed *= 0.6f; Damage = 14.f; ScaleMul = 1.3f;
		BodyCol = FLinearColor(0.35f, 0.15f, 0.9f); HeadCol = FLinearColor(0.12f, 0.06f, 0.3f);
	}
	HP = MaxHP;
	if (BodyMat) BodyMat->SetVectorParameterValue(TEXT("Paint Tint"), BodyCol);
	if (HeadMat) HeadMat->SetVectorParameterValue(TEXT("Paint Tint"), HeadCol);
}

void ATrainingBot::Deactivate()
{
	bActive = false;
	Telegraph = 0.f;
}

void ATrainingBot::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 사격 궤적 잠깐 표시
	if (ShotLineTime > 0.f)
	{
		ShotLineTime -= DeltaTime;
		DrawDebugLine(GetWorld(), ShotFrom, ShotTo, bShotHit ? FColor(255, 60, 60) : FColor(255, 200, 80), false, 0.f, 0, 3.f);
	}
	// 총구 섬광: 발사 직후 0.06초
	if (MuzzleLight)
	{
		const bool bFlash = ShotLineTime > 0.06f;
		MuzzleLight->SetIntensity(bFlash ? 40000.f : 0.f);
		if (bFlash) MuzzleLight->SetWorldLocation(ShotFrom);
	}

	if (FlashTime > 0.f)
	{
		FlashTime -= DeltaTime;
		if (FlashTime <= 0.f)
		{
			if (BodyMat) BodyMat->SetVectorParameterValue(TEXT("Paint Tint"), BodyCol);
			if (HeadMat) HeadMat->SetVectorParameterValue(TEXT("Paint Tint"), HeadCol);
		}
	}

	// 쓰러지는 연출 (사망 후 약 0.6초)
	if (DeathT >= 0.f)
	{
		DeathT += DeltaTime;
		const float A = FMath::Clamp(DeathT / 0.6f, 0.f, 1.f);
		const float E = A * A;   // 점점 빨라지는 낙하
		FRotator R = GetActorRotation();
		R.Pitch = 82.f * E;      // 뒤로 넘어짐
		SetActorRotation(R);
		FVector L = GetActorLocation();
		L.Z = DeathBaseZ - 62.f * E;
		SetActorLocation(L);
		if (A >= 1.f)
			SetActorHiddenInGame(true);
		return;
	}

	// 등장 연출: 작게 시작해 살짝 오버슛하며 커짐
	if (SpawnT < 1.f)
	{
		SpawnT = FMath::Min(1.f, SpawnT + DeltaTime / 0.35f);
		const float T = SpawnT - 1.f;
		SetActorScale3D(FVector(FMath::Max(0.01f, 1.f + 2.2f * T * T * T + 1.2f * T * T) * ScaleMul));   // easeOutBack
	}

	if (!bAlive || !bActive)
		return;
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
		return;

	// 플레이어를 바라봄 (수평)
	FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
	ToPlayer.Z = 0.f;
	const float Dist = ToPlayer.Size();
	if (Dist < 1.f)
		return;
	const FVector Dir = ToPlayer / Dist;

	// 이동: 멀면 접근, 너무 가까우면 후퇴, 그 사이에서는 좌우 이동
	FVector Move = FVector::ZeroVector;
	const bool bLOS = HasLineOfSight(Player);
	if (!bLOS || Dist > PreferredDistance + 200.f) Move = Dir;   // 시선이 막히면 돌아서 접근
	else if (Dist < PreferredDistance - 300.f)     Move = -Dir;
	StrafeTimer -= DeltaTime;
	if (StrafeTimer <= 0.f)
	{
		StrafeTimer = FMath::FRandRange(0.8f, 2.0f);
		StrafeDir = -StrafeDir;
	}
	const float Slow = Telegraph > 0.f ? 0.25f : 1.f;   // 조준 중에는 거의 멈춤
	Move += FVector(-Dir.Y, Dir.X, 0.f) * StrafeDir * 0.7f;
	FVector MoveDirN = Move.GetSafeNormal();
	// 벽/엄폐물을 통과하지 않도록 진행 방향이 막히면 비스듬히 비켜 간다
	if (!MoveDirN.IsNearlyZero())
	{
		FCollisionQueryParams Q; Q.AddIgnoredActor(this);
		const FCollisionShape Sph = FCollisionShape::MakeSphere(42.f);
		auto Blocked = [&](const FVector& D)
		{
			return GetWorld()->SweepTestByChannel(GetActorLocation(), GetActorLocation() + D * 90.f, FQuat::Identity, ECC_Visibility, Sph, Q);
		};
		if (Blocked(MoveDirN))
		{
			static const float Angles[6] = { 50.f, -50.f, 100.f, -100.f, 150.f, -150.f };
			FVector Pick = FVector::ZeroVector;
			const float Flip = StrafeDir;
			for (float A : Angles)
			{
				const FVector Try = MoveDirN.RotateAngleAxis(A * Flip, FVector::UpVector);
				if (!Blocked(Try)) { Pick = Try; break; }
			}
			if (Pick.IsNearlyZero()) StrafeDir = -StrafeDir;
			MoveDirN = Pick;
		}
	}
	SetActorLocation(GetActorLocation() + MoveDirN * MoveSpeed * Slow * DeltaTime);
	AnimateBody(DeltaTime, MoveDirN, MoveDirN.IsNearlyZero() ? 0.f : MoveSpeed * Slow);

	// 사격: 예고(조준선) → 발사
	if (Telegraph > 0.f)
	{
		Telegraph -= DeltaTime;
		if (!bLOS) { Telegraph = 0.f; return; }
		const FVector Muzzle = Gun->GetComponentLocation() + GetActorForwardVector() * 40.f;
		TelegraphTarget = Player->GetActorLocation() + FVector(0.f, 0.f, 40.f);
		DrawDebugLine(GetWorld(), Muzzle, TelegraphTarget, FColor(255, 40, 40), false, 0.f, 0, 1.2f);
		if (HeadMat) HeadMat->SetVectorParameterValue(TEXT("Paint Tint"), FLinearColor(1.f, 1.f, 0.2f));
		if (Telegraph <= 0.f)
		{
			Fire();
			FlashTime = 0.05f;
			FireTimer = FireInterval * FMath::FRandRange(0.8f, 1.2f);
		}
	}
	else
	{
		FireTimer -= DeltaTime;
		if (FireTimer <= 0.f && bLOS)
			Telegraph = TelegraphTime;
	}
}

void ATrainingBot::Fire()
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player) return;
	const bool bHit = FMath::FRand() < Accuracy && HasLineOfSight(Player);
	ShotFrom = Gun->GetComponentLocation() + GetActorForwardVector() * 40.f;
	ShotTo = Player->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	if (!bHit)
		ShotTo += FVector(FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(-60.f, 120.f));
	bShotHit = bHit;
	ShotLineTime = 0.12f;
	// 발사음: 거리에 따라 작아짐 (멀리서 쏴도 들리게 최소 볼륨 유지)
	if (USoundBase* Snd = LoadObject<USoundBase>(nullptr, TEXT("/Game/Weapons/Sounds/snd_imp/AR_Shot.AR_Shot")))
	{
		const float Dist = FVector::Dist(GetActorLocation(), Player->GetActorLocation());
		UGameplayStatics::PlaySoundAtLocation(this, Snd, GetActorLocation(), FMath::Clamp(1.1f - Dist / 4500.f, 0.15f, 0.8f), FMath::FRandRange(0.9f, 1.05f));
	}
	RecoilT = 0.15f;
	if (bHit)
		OnShotPlayer.ExecuteIfBound(this, Damage);
}

float ATrainingBot::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
                               AController* EventInstigator, AActor* DamageCauser)
{
	if (!bAlive || !bActive)
		return 0.f;

	bool bHeadshot = false;
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& P = static_cast<const FPointDamageEvent&>(DamageEvent);
		bHeadshot = P.HitInfo.GetComponent() == Head;
	}
	HP -= bHeadshot ? MaxHP : FMath::Max(1, FMath::CeilToInt(DamageAmount));   // 헤드샷은 즉사
	FlashTime = 0.12f;
	HitT = 0.18f;
	if (UMaterialInstanceDynamic* M = bHeadshot ? HeadMat.Get() : BodyMat.Get())
		M->SetVectorParameterValue(TEXT("Paint Tint"), FLinearColor(0.1f, 1.f, 0.2f));

	if (HP <= 0)
	{
		bAlive = false;
		SetActorEnableCollision(false);
		DeathT = 0.f;
		DeathBaseZ = GetActorLocation().Z;
		Telegraph = 0.f;
		OnKilled.ExecuteIfBound(this, bHeadshot);
		SetLifeSpan(1.4f);
	}
	else if (HitAnims.Num() > 0)
	{
		// 피격 반응 모션 (한 번 재생 후 이동/조준 모션으로 복귀)
		UAnimSequence* A = HitAnims[FMath::RandRange(0, HitAnims.Num() - 1)];
		Mesh->PlayAnimation(A, false);
		CurAnim = nullptr;
		HitReactT = FMath::Min(A->GetPlayLength(), 0.7f);
	}
	return DamageAmount;
}

void ATrainingBot::AnimateBody(float DeltaTime, const FVector& MoveDir, float MoveSpeedNow)
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	FVector ToPlayer = Player ? Player->GetActorLocation() - GetActorLocation() : GetActorForwardVector();
	ToPlayer.Z = 0.f;
	const float Yaw = ToPlayer.IsNearlyZero() ? GetActorRotation().Yaw : ToPlayer.Rotation().Yaw;

	// 걷기: 이동 중 상하 바운스 + 좌우 기울임(스트레이프 방향) + 앞뒤 기울임(접근/후퇴)
	const bool bMoving = MoveSpeedNow > 20.f;
	BobPhase += DeltaTime * (bMoving ? 11.f * (MoveSpeedNow / 260.f) : 0.f);
	const FVector Fwd = FRotator(0.f, Yaw, 0.f).Vector();
	const FVector Rgt = FVector(-Fwd.Y, Fwd.X, 0.f);   // 캐릭터 오른쪽
	const float Side = bMoving ? FVector::DotProduct(MoveDir, Rgt) : 0.f;
	const float Front = bMoving ? FVector::DotProduct(MoveDir, Fwd) : 0.f;
	RollLean = FMath::FInterpTo(RollLean, Side * 9.f, DeltaTime, 8.f);
	PitchLean = FMath::FInterpTo(PitchLean, -Front * 7.f, DeltaTime, 8.f);

	// 피격 경련 / 반동 타이머
	HitT = FMath::Max(0.f, HitT - DeltaTime);
	RecoilT = FMath::Max(0.f, RecoilT - DeltaTime);
	AimAlpha = FMath::FInterpTo(AimAlpha, Telegraph > 0.f ? 1.f : 0.f, DeltaTime, 14.f);

	const float HitK = HitT / 0.18f;
	const float RecK = RecoilT / 0.15f;
	// 몸통 회전: 요(플레이어 조준) + 기울임 + 피격 시 뒤로 젖힘 + 발사 반동 시 살짝 뒤로
	const FRotator Target(PitchLean + 14.f * HitK + 4.f * RecK, Yaw, RollLean + 6.f * HitK * ((FMath::Fmod(BobPhase * 7.f, 2.f) < 1.f) ? 1.f : -1.f));
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Target, DeltaTime, 10.f));

	// 걷기 애니메이션 선택: 플레이어를 바라본 채 이동하므로 이동 방향에 따라 앞/뒤/좌/우 조깅. 조준 중/정지 = 조준 자세
	UAnimSequence* Want = AnimIdle;
	if (bMoving && Telegraph <= 0.f)
	{
		if (FMath::Abs(Front) >= FMath::Abs(Side)) Want = Front >= 0.f ? AnimFwd.Get() : AnimBwd.Get();
		else Want = Side >= 0.f ? AnimRight.Get() : AnimLeft.Get();
	}
	HitReactT = FMath::Max(0.f, HitReactT - DeltaTime);
	if (HitReactT <= 0.f && Want && Want != CurAnim)
	{
		Mesh->PlayAnimation(Want, true);
		CurAnim = Want;
	}
}

bool ATrainingBot::HasLineOfSight(const AActor* Player) const
{
	if (!Player) return false;
	FHitResult H;
	FCollisionQueryParams Q; Q.AddIgnoredActor(this);
	const FVector From = GetActorLocation() + FVector(0.f, 0.f, 40.f);
	const FVector To = Player->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	if (!GetWorld()->LineTraceSingleByChannel(H, From, To, ECC_Visibility, Q))
		return true;
	return H.GetActor() == Player;
}
