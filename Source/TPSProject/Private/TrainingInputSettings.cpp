#include "TrainingInputSettings.h"

#include "Kismet/GameplayStatics.h"

float FTrainingInput::General = 50.f;
float FTrainingInput::Aim = 50.f;
float FTrainingInput::Scope = 50.f;
float FTrainingInput::Vertical = 1.f;
TArray<FKey> FTrainingInput::Keys;
int32 FTrainingInput::KeysVersion = 0;
bool FTrainingInput::bLoaded = false;

static const TCHAR* GSlot = TEXT("TrainingInput");

FKey FTrainingInput::DefaultKey(ETrainingAction A)
{
	switch (A)
	{
	case ETrainingAction::Holster: return EKeys::X;
	case ETrainingAction::Slot1:   return EKeys::One;
	case ETrainingAction::Slot2:   return EKeys::Two;
	case ETrainingAction::Reload:  return EKeys::R;
	case ETrainingAction::Pause:   return EKeys::P;
	case ETrainingAction::Help:    return EKeys::H;
	case ETrainingAction::Start:   return EKeys::Enter;
	case ETrainingAction::LeanLeft:  return EKeys::Q;
	case ETrainingAction::LeanRight: return EKeys::E;
	case ETrainingAction::Crouch:    return EKeys::C;
	case ETrainingAction::Prone:     return EKeys::Z;
	case ETrainingAction::View:      return EKeys::V;
	case ETrainingAction::Swap:      return EKeys::T;
	case ETrainingAction::Sprint:    return EKeys::LeftShift;
	case ETrainingAction::Inventory: return EKeys::Tab;
	case ETrainingAction::Pickup:    return EKeys::F;
	case ETrainingAction::FireMode:  return EKeys::B;
	case ETrainingAction::Combat:    return EKeys::G;
	default:                       return EKeys::Invalid;
	}
}

void FTrainingInput::ResetDefaults()
{
	General = Aim = Scope = 50.f;
	Vertical = 1.f;
	Keys.SetNum(static_cast<int32>(ETrainingAction::Count));
	for (int32 i = 0; i < Keys.Num(); ++i)
		Keys[i] = DefaultKey(static_cast<ETrainingAction>(i));
	++KeysVersion;
}

void FTrainingInput::EnsureLoaded()
{
	if (bLoaded) return;
	bLoaded = true;
	ResetDefaults();
	if (UGameplayStatics::DoesSaveGameExist(GSlot, 0))
	{
		if (UTrainingInputSave* S = Cast<UTrainingInputSave>(UGameplayStatics::LoadGameFromSlot(GSlot, 0)))
		{
			General = FMath::Clamp(S->General, 0.f, 100.f);
			Aim = FMath::Clamp(S->Aim, 0.f, 100.f);
			Scope = FMath::Clamp(S->Scope, 0.f, 100.f);
			Vertical = FMath::Clamp(S->Vertical, 0.5f, 2.f);
			if (S->Keys.Num() == Keys.Num())
				for (int32 i = 0; i < Keys.Num(); ++i)
					if (S->Keys[i].IsValid()) Keys[i] = S->Keys[i];
			++KeysVersion;
		}
	}
}

void FTrainingInput::Save()
{
	if (UTrainingInputSave* S = Cast<UTrainingInputSave>(UGameplayStatics::CreateSaveGameObject(UTrainingInputSave::StaticClass())))
	{
		S->General = General; S->Aim = Aim; S->Scope = Scope; S->Vertical = Vertical;
		S->Keys = Keys;
		UGameplayStatics::SaveGameToSlot(S, GSlot, 0);
	}
}

FKey FTrainingInput::GetKey(ETrainingAction A)
{
	EnsureLoaded();
	const int32 i = static_cast<int32>(A);
	return Keys.IsValidIndex(i) ? Keys[i] : EKeys::Invalid;
}

void FTrainingInput::SetKey(ETrainingAction A, const FKey& NewKey)
{
	EnsureLoaded();
	const int32 i = static_cast<int32>(A);
	if (!Keys.IsValidIndex(i) || !NewKey.IsValid()) return;
	for (int32 j = 0; j < Keys.Num(); ++j)
		if (j != i && Keys[j] == NewKey)
			Keys[j] = Keys[i]; // 충돌: 서로 맞바꿈
	Keys[i] = NewKey;
	++KeysVersion;
}

FString FTrainingInput::ActionLabel(ETrainingAction A)
{
	switch (A)
	{
	case ETrainingAction::Holster: return TEXT("무기 해제 / 장착");
	case ETrainingAction::Slot1:   return TEXT("1번 무기 (왼쪽 어깨)");
	case ETrainingAction::Slot2:   return TEXT("2번 무기 (오른쪽 어깨)");
	case ETrainingAction::Reload:  return TEXT("재장전");
	case ETrainingAction::Pause:   return TEXT("일시정지");
	case ETrainingAction::Help:    return TEXT("도움말");
	case ETrainingAction::Start:   return TEXT("훈련 시작");
	case ETrainingAction::LeanLeft:  return TEXT("왼쪽으로 기울이기");
	case ETrainingAction::LeanRight: return TEXT("오른쪽으로 기울이기");
	case ETrainingAction::Crouch:    return TEXT("앉기");
	case ETrainingAction::Prone:     return TEXT("엎드리기");
	case ETrainingAction::View:      return TEXT("1인칭 / 3인칭");
	case ETrainingAction::Swap:      return TEXT("카메라 어깨 전환");
	case ETrainingAction::Sprint:    return TEXT("달리기 (누르고 W)");
	case ETrainingAction::Inventory: return TEXT("무기 슬롯 창");
	case ETrainingAction::Pickup:    return TEXT("줍기");
	case ETrainingAction::FireMode:  return TEXT("단발/연발 전환");
	case ETrainingAction::Combat:    return TEXT("교전 맵 입장/복귀");
	default:                       return TEXT("");
	}
}

FString FTrainingInput::KeyLabel(ETrainingAction A)
{
	return GetKey(A).GetDisplayName().ToString();
}
