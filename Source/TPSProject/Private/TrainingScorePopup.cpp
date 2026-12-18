#include "TrainingScorePopup.h"

#include "Components/TextRenderComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"

ATrainingScorePopup::ATrainingScorePopup()
{
	PrimaryActorTick.bCanEverTick = true;

	TextComp = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Text"));
	SetRootComponent(TextComp);
	TextComp->SetHorizontalAlignment(EHTA_Center);
	TextComp->SetVerticalAlignment(EVRTA_TextCenter);
	TextComp->SetWorldSize(45.f);
	TextComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATrainingScorePopup::Init(const FString& Text, const FColor& Color)
{
	TextComp->SetText(FText::FromString(Text));
	TextComp->SetTextRenderColor(Color);
}

void ATrainingScorePopup::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Age += DeltaTime;
	if (Age >= Lifetime)
	{
		Destroy();
		return;
	}

	// 위로 떠오르기
	AddActorWorldOffset(FVector(0.f, 0.f, 160.f * DeltaTime));

	// 카메라를 바라보기 (텍스트는 +X 방향에서 보면 읽힌다)
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const FVector ToCam = Cam->GetCameraLocation() - GetActorLocation();
		SetActorRotation(ToCam.Rotation());
	}

	// 끝 40%에서 작아지며 사라짐
	const float T = Age / Lifetime;
	const float Scale = T < 0.6f ? 1.f : FMath::Lerp(1.f, 0.f, (T - 0.6f) / 0.4f);
	SetActorScale3D(FVector(Scale));
}
