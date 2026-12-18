#include "CombatArena.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "TPSPlayer.h"

ACombatArena::ACombatArena()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) CubeMesh = Cube.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Game/Training/M_TrainingTarget.M_TrainingTarget"));
	if (Mat.Succeeded()) BaseMat = Mat.Object;
}

void ACombatArena::BeginPlay()
{
	Super::BeginPlay();
	Build();
}

UStaticMeshComponent* ACombatArena::Box(const FVector& Center, const FVector& Size, const FLinearColor& Color)
{
	if (!CubeMesh) return nullptr;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(CubeMesh);
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(Root);
	C->RegisterComponent();
	C->SetRelativeLocation(Center);
	C->SetRelativeScale3D(Size / 100.f);   // 기본 큐브는 100cm
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->SetCastShadow(true);
	if (BaseMat)
	{
		const uint32 Key = Color.ToFColor(true).DWColor();
		TObjectPtr<UMaterialInstanceDynamic>* Found = Mats.Find(Key);
		if (!Found)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(BaseMat, this);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor(Color.R * 0.3f, Color.G * 0.3f, Color.B * 0.3f));
			Found = &Mats.Add(Key, M);
		}
		C->SetMaterial(0, Found->Get());
	}
	return C;
}

void ACombatArena::Build()
{
	const FLinearColor Ground(0.10f, 0.11f, 0.10f), Wall(0.28f, 0.29f, 0.31f), Concrete(0.42f, 0.42f, 0.40f);
	const FLinearColor Crate(0.34f, 0.22f, 0.10f), Metal(0.16f, 0.20f, 0.24f), Accent(0.55f, 0.12f, 0.12f);
	const float T = 40.f;   // 벽 두께

	// 바닥 (윗면이 Z=0)
	Box(FVector(0.f, 0.f, -50.f), FVector(Half * 2.f + 200.f, Half * 2.f + 200.f, 100.f), Ground);
	// 외벽
	const float WH = 600.f;
	Box(FVector(0.f, Half, WH * 0.5f), FVector(Half * 2.f, T, WH), Wall);
	Box(FVector(0.f, -Half, WH * 0.5f), FVector(Half * 2.f, T, WH), Wall);
	Box(FVector(Half, 0.f, WH * 0.5f), FVector(T, Half * 2.f, WH), Wall);
	Box(FVector(-Half, 0.f, WH * 0.5f), FVector(T, Half * 2.f, WH), Wall);

	// ---- 건물 A (북쪽-중앙): 문이 2개인 사각 건물 ----
	auto Building = [&](const FVector2D& C, const FVector2D& S, bool bDoorWest, bool bDoorEast, bool bDoorSouth, bool bDoorNorth, const FLinearColor& Col)
	{
		const float H = 380.f, Door = 260.f;
		const float X0 = C.X - S.X * 0.5f, X1 = C.X + S.X * 0.5f, Y0 = C.Y - S.Y * 0.5f, Y1 = C.Y + S.Y * 0.5f;
		auto HWall = [&](float Y, bool bDoor)   // X 방향 벽
		{
			if (!bDoor) { Box(FVector(C.X, Y, H * 0.5f), FVector(S.X, T, H), Col); return; }
			const float Seg = (S.X - Door) * 0.5f;
			Box(FVector(X0 + Seg * 0.5f, Y, H * 0.5f), FVector(Seg, T, H), Col);
			Box(FVector(X1 - Seg * 0.5f, Y, H * 0.5f), FVector(Seg, T, H), Col);
			Box(FVector(C.X, Y, H - 60.f), FVector(Door, T, 120.f), Col);
		};
		auto VWall = [&](float X, bool bDoor)   // Y 방향 벽
		{
			if (!bDoor) { Box(FVector(X, C.Y, H * 0.5f), FVector(T, S.Y, H), Col); return; }
			const float Seg = (S.Y - Door) * 0.5f;
			Box(FVector(X, Y0 + Seg * 0.5f, H * 0.5f), FVector(T, Seg, H), Col);
			Box(FVector(X, Y1 - Seg * 0.5f, H * 0.5f), FVector(T, Seg, H), Col);
			Box(FVector(X, C.Y, H - 60.f), FVector(T, Door, 120.f), Col);
		};
		HWall(Y0, bDoorSouth); HWall(Y1, bDoorNorth); VWall(X0, bDoorWest); VWall(X1, bDoorEast);
		Box(FVector(C.X, C.Y, H + 20.f), FVector(S.X + 60.f, S.Y + 60.f, 40.f), Metal);   // 지붕
		// 실내 엄폐
		Box(FVector(C.X - S.X * 0.2f, C.Y + S.Y * 0.15f, 60.f), FVector(160.f, 160.f, 120.f), Crate);
		Box(FVector(C.X + S.X * 0.2f, C.Y - S.Y * 0.15f, 55.f), FVector(220.f, 60.f, 110.f), Concrete);
	};
	Building(FVector2D(300.f, 2200.f), FVector2D(1500.f, 1100.f), true, true, true, false, Wall);
	Building(FVector2D(900.f, -2300.f), FVector2D(1300.f, 1000.f), true, false, false, true, Concrete);

	// ---- 중앙 긴 벽(저격 라인 차단) + 바리케이드 ----
	Box(FVector(-800.f, 0.f, 150.f), FVector(60.f, 1400.f, 300.f), Concrete);
	Box(FVector(-800.f, -1100.f, 55.f), FVector(60.f, 500.f, 110.f), Accent);
	Box(FVector(2400.f, 200.f, 150.f), FVector(60.f, 1800.f, 300.f), Concrete);

	// ---- 무작위 엄폐물 (고정 시드: 매번 같은 맵) ----
	FRandomStream R(20251218);
	int32 Placed = 0;
	for (int32 Try = 0; Try < 200 && Placed < 38; ++Try)
	{
		const FVector P(R.FRandRange(-Half + 500.f, Half - 500.f), R.FRandRange(-Half + 500.f, Half - 500.f), 0.f);
		if (P.X < -3300.f && FMath::Abs(P.Y) < 900.f) continue;               // 플레이어 시작 구역은 비워 둠
		if (FVector2D::Distance(FVector2D(P), FVector2D(300.f, 2200.f)) < 1100.f) continue;   // 건물 A 주변
		if (FVector2D::Distance(FVector2D(P), FVector2D(900.f, -2300.f)) < 1000.f) continue;  // 건물 B 주변
		const int32 Kind = R.RandRange(0, 3);
		const float Yaw = R.FRandRange(0.f, 90.f);
		FVector S; FLinearColor C;
		if (Kind == 0)      { S = FVector(150.f, 150.f, 120.f); C = Crate; }                // 상자
		else if (Kind == 1) { S = FVector(320.f, 70.f, 115.f);  C = Concrete; }             // 콘크리트 바리케이드
		else if (Kind == 2) { S = FVector(200.f, 200.f, 220.f); C = Metal; }                // 컨테이너 조각
		else                { S = FVector(260.f, 80.f, 160.f);  C = Wall; }                 // 낮은 벽
		if (UStaticMeshComponent* B = Box(FVector(P.X, P.Y, S.Z * 0.5f), S, C))
			B->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
		++Placed;
	}
	// 봇이 나올 만한 고정 지점 (동쪽 절반)
	for (int32 i = 0; i < 12; ++i)
		BotSpots.Add(FVector(R.FRandRange(500.f, Half - 500.f), R.FRandRange(-Half + 600.f, Half - 600.f), 0.f));
}

FVector ACombatArena::GetPlayerStart() const
{
	return GetActorLocation() + FVector(-Half + 600.f, 0.f, 110.f);
}

FRotator ACombatArena::GetPlayerStartRot() const
{
	return FRotator(0.f, 0.f, 0.f);   // +X(동쪽)을 바라봄
}

FVector ACombatArena::PickBotSpawn(const FVector& PlayerLoc) const
{
	const FVector Origin = GetActorLocation();
	FVector Best = Origin + FVector(2000.f, 0.f, 90.f);
	float BestScore = -1.f;
	for (int32 Try = 0; Try < 14 && BotSpots.Num() > 0; ++Try)
	{
		const FVector L = Origin + BotSpots[FMath::RandRange(0, BotSpots.Num() - 1)] + FVector(0.f, 0.f, 75.f);
		const float D = FVector::Dist2D(L, PlayerLoc);
		if (D < 2200.f) continue;
		if (GetWorld()->OverlapBlockingTestByChannel(L, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(60.f))) continue;   // 벽/상자 안은 제외
		FHitResult H;
		FCollisionQueryParams Q; Q.AddIgnoredActor(this);
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(H, L, PlayerLoc + FVector(0.f, 0.f, 60.f), ECC_Visibility);
		float Score = D + (bBlocked ? 3000.f : 0.f) + FMath::FRand() * 800.f;   // 가려진 곳, 먼 곳 선호
		if (Score > BestScore) { BestScore = Score; Best = L; }
	}
	return Best;
}

void ACombatArena::ClearWeaponPickups()
{
	ClearHealthPacks();
	for (TWeakObjectPtr<AActor>& P : Pickups)
		if (P.IsValid()) P->Destroy();
	Pickups.Reset();
}

void ACombatArena::ClearHealthPacks()
{
	for (FPack& P : Packs)
	{
		if (P.Comp.IsValid()) P.Comp->DestroyComponent();
		if (P.Cross.IsValid()) P.Cross->DestroyComponent();
	}
	Packs.Reset();
}

void ACombatArena::SpawnHealthPacks()
{
	ClearHealthPacks();
	const FVector2D Spots[] = { {-Half + 2200.f, 1500.f}, {-Half + 2200.f, -1500.f}, {-600.f, 900.f}, {-600.f, -900.f}, {Half - 2000.f, 1400.f}, {Half - 2000.f, -1400.f} };
	for (const FVector2D& S : Spots)
	{
		FVector L(S.X, S.Y, 25.f);
		for (int32 k = 0; k < 8; ++k)   // 벽/상자 안이면 조금씩 옮김
		{
			if (!GetWorld()->OverlapBlockingTestByChannel(GetActorLocation() + L, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeBox(FVector(45.f)))) break;
			L.X += 160.f; L.Y += 90.f;
		}
		FPack P;
		P.Comp = Box(L, FVector(50.f, 50.f, 32.f), FLinearColor(0.1f, 0.9f, 0.2f));
		P.Cross = Box(L + FVector(0.f, 0.f, 20.f), FVector(34.f, 12.f, 6.f), FLinearColor(1.f, 1.f, 1.f));
		for (UStaticMeshComponent* C : { P.Comp.Get(), P.Cross.Get() })
			if (C) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); }
		Packs.Add(P);
	}
}

bool ACombatArena::TickHealthPacks(float DeltaTime, const FVector& PlayerLoc, bool bNeedHeal)
{
	PackT += DeltaTime;
	bool bTaken = false;
	for (FPack& P : Packs)
	{
		if (!P.Comp.IsValid()) continue;
		if (P.Respawn > 0.f)
		{
			P.Respawn -= DeltaTime;
			if (P.Respawn <= 0.f)
			{
				P.Comp->SetVisibility(true);
				if (P.Cross.IsValid()) P.Cross->SetVisibility(true);
			}
			continue;
		}
		const FRotator Spin(0.f, PackT * 90.f, 0.f);   // 천천히 회전해서 눈에 띄게
		P.Comp->SetRelativeRotation(Spin);
		if (P.Cross.IsValid()) P.Cross->SetRelativeRotation(Spin);
		if (bNeedHeal && !bTaken && FVector::Dist2D(P.Comp->GetComponentLocation(), PlayerLoc) < 110.f)
		{
			bTaken = true;
			P.Respawn = 25.f;
			P.Comp->SetVisibility(false);
			if (P.Cross.IsValid()) P.Cross->SetVisibility(false);
		}
	}
	return bTaken;
}

void ACombatArena::SpawnWeaponPickups()
{
	ClearWeaponPickups();
	const FVector Base = GetActorLocation() + FVector(-Half + 900.f, 0.f, 0.f);
	// 0 SR, 1 DMR, 2 AR (왼쪽부터)
	for (int32 i = 0; i < 3; ++i)
		if (AActor* A = ATPSPlayer::SpawnGunPickup(GetWorld(), Base + FVector(0.f, -260.f + 260.f * i, 0.f), 0.f, i == 0 ? 0 : (i == 1 ? 1 : 2)))
			Pickups.Add(A);
	SpawnHealthPacks();
}
