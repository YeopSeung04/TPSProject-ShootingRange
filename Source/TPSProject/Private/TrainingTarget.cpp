#include "TrainingTarget.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ATrainingTarget::ATrainingTarget()
{
	PrimaryActorTick.bCanEverTick = true;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Body);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sph(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Cyl.Succeeded())
	{
		Body->SetStaticMesh(Cyl.Object);
		Body->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.4f)); // 높이 약 140cm
	}
	if (Sph.Succeeded())
	{
		Head->SetStaticMesh(Sph.Object);
		Head->SetRelativeLocation(FVector(0.f, 0.f, 85.f));
		Head->SetRelativeScale3D(FVector(0.35f / 0.6f, 0.35f / 0.6f, 0.35f / 1.4f)); // 부모 스케일 상쇄
	}

	// 색상 파라미터("Color")를 가진 단색 머티리얼 (Content/Training/M_TrainingTarget)
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TargetMat(TEXT("/Game/Training/M_TrainingTarget.M_TrainingTarget"));
	if (TargetMat.Succeeded())
	{
		Body->SetMaterial(0, TargetMat.Object);
		Head->SetMaterial(0, TargetMat.Object);
	}

	// 총알(Visibility 트레이스)에 맞아야 한다.
	for (UStaticMeshComponent* C : { Body.Get(), Head.Get() })
	{
		C->SetCollisionProfileName(TEXT("BlockAll"));
	}
}

void ATrainingTarget::BeginPlay()
{
	Super::BeginPlay();
	Origin = GetActorLocation();

	BodyMat = Body->CreateAndSetMaterialInstanceDynamic(0);
	HeadMat = Head->CreateAndSetMaterialInstanceDynamic(0);
	if (BodyMat) BodyMat->SetVectorParameterValue(TEXT("Color"), BodyColor);
	if (HeadMat) HeadMat->SetVectorParameterValue(TEXT("Color"), HeadColor);
}

void ATrainingTarget::MakeDecoy()
{
	bDecoy = true;
	BodyPoints = -100;
	HeadPoints = -100;
	BodyColor = FLinearColor(0.1f, 0.3f, 1.f);
	HeadColor = FLinearColor(0.3f, 0.7f, 1.f);
	if (BodyMat) BodyMat->SetVectorParameterValue(TEXT("Color"), BodyColor);
	if (HeadMat) HeadMat->SetVectorParameterValue(TEXT("Color"), HeadColor);
}

void ATrainingTarget::MakeGolden()
{
	bGolden = true;
	BodyPoints = 150;
	HeadPoints = 300;
	BodyColor = FLinearColor(1.f, 0.65f, 0.f);
	HeadColor = FLinearColor(1.f, 0.9f, 0.2f);
	BaseBodyScale *= 0.7f;
	Body->SetRelativeScale3D(BaseBodyScale);
	if (BodyMat) BodyMat->SetVectorParameterValue(TEXT("Color"), BodyColor);
	if (HeadMat) HeadMat->SetVectorParameterValue(TEXT("Color"), HeadColor);
}

void ATrainingTarget::Setup(ETargetMode InMode, float InStrafeRange, float InSpeed, float InPopUpInterval)
{
	Mode = InMode;
	StrafeRange = InStrafeRange;
	Speed = InSpeed;
	PopUpInterval = InPopUpInterval;
	Origin = GetActorLocation();
	Elapsed = FMath::FRandRange(0.f, 3.f); // 표적끼리 위상을 어긋나게
	SetUp(Mode != ETargetMode::PopUp);
}

void ATrainingTarget::Deactivate()
{
	bActive = false;
	SetUp(false);
}

void ATrainingTarget::SetUp(bool bNewUp)
{
	bUp = bNewUp;
	SetActorHiddenInGame(!bUp);
	SetActorEnableCollision(bUp);
}

void ATrainingTarget::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bActive)
		return;

	Elapsed += DeltaTime;

	if (Mode == ETargetMode::Strafe)
	{
		const FVector Right = GetActorRightVector();
		SetActorLocation(Origin + Right * FMath::Sin(Elapsed * Speed) * StrafeRange);
	}
	else if (Mode == ETargetMode::PopUp)
	{
		// 주기마다 올라왔다 내려감(올라와 있는 시간 = 주기의 절반)
		const bool bShouldBeUp = FMath::Fmod(Elapsed, PopUpInterval) < PopUpInterval * 0.5f;
		if (bShouldBeUp != bUp)
			SetUp(bShouldBeUp);
	}

	// 피격 펀치: 맞으면 잠깐 커졌다가 원래 크기로
	if (PunchTime > 0.f)
	{
		PunchTime = FMath::Max(0.f, PunchTime - DeltaTime);
		Body->SetRelativeScale3D(BaseBodyScale * (1.f + 0.25f * (PunchTime / 0.15f)));
	}

	// 피격 플래시 복구
	if (FlashTime > 0.f)
	{
		FlashTime -= DeltaTime;
		if (FlashTime <= 0.f)
		{
			if (BodyMat) BodyMat->SetVectorParameterValue(TEXT("Color"), BodyColor);
			if (HeadMat) HeadMat->SetVectorParameterValue(TEXT("Color"), HeadColor);
		}
	}
}

float ATrainingTarget::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
                                  AController* EventInstigator, AActor* DamageCauser)
{
	if (!bActive || !bUp)
		return 0.f;

	// 머리 컴포넌트에 맞았는지 판정 (Point damage일 때만 HitInfo 사용 가능)
	bool bHeadshot = false;
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& PointEvent = static_cast<const FPointDamageEvent&>(DamageEvent);
		bHeadshot = PointEvent.HitInfo.GetComponent() == Head;
	}

	Flash(bHeadshot ? Head.Get() : Body.Get());
	OnTargetHit.ExecuteIfBound(this, bHeadshot ? HeadPoints : BodyPoints);

	// 맞으면 잠깐 내려갔다 올라오는 느낌을 위해 PopUp 표적은 즉시 숨김
	if (Mode == ETargetMode::PopUp)
	{
		// 같은 주기 안에서 다시 올라오지 않도록 '내려가 있는 구간'으로 시간을 건너뜀
		Elapsed = FMath::FloorToFloat(Elapsed / PopUpInterval) * PopUpInterval + PopUpInterval * 0.5f;
		SetUp(false);
	}

	return DamageAmount;
}

void ATrainingTarget::Flash(UStaticMeshComponent* Comp)
{
	UMaterialInstanceDynamic* Mat = (Comp == Head) ? HeadMat.Get() : BodyMat.Get();
	if (Mat)
		Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.1f, 1.f, 0.2f));
	FlashTime = 0.15f;
	PunchTime = 0.15f;
}
