#include "TrainingHUD.h"

#include "TrainingRangeManager.h"
#include "TrainingInputSettings.h"
#include "TPSPlayer.h"
#include "TrainingBot.h"
#include "EngineUtils.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "CanvasItem.h"
#include "RenderResource.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Font.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"

namespace
{
	// Valorant/Overwatch 풍 팔레트 (Figma "HUD Colors v3"). Figma의 sRGB 값을 그대로 쓰기 위해 sRGB->Linear 변환
	FLinearColor Srgb(uint8 R, uint8 G, uint8 B, float A = 1.f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor(R, G, B));
		C.A = A;
		return C;
	}
	const FLinearColor ColText = Srgb(236, 232, 225);          // off-white
	const FLinearColor ColDim = Srgb(118, 128, 121);
	const FLinearColor ColAccent = Srgb(255, 70, 85);          // coral red
	const FLinearColor ColGold = Srgb(255, 200, 60);
	const FLinearColor ColRed = Srgb(255, 70, 85);
	const FLinearColor ColGreen = Srgb(70, 255, 255);          // cyan (성공/정확도)
	const FLinearColor ColNavy = Srgb(15, 25, 35, 0.92f);
	const FLinearColor ColPanel = Srgb(15, 25, 35, 0.85f);
}

void ATrainingHUD::EnsureNumFont()
{
	if (bTriedNumFont) return;
	bTriedNumFont = true;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Training/Fonts/BarlowCondensed-BoldItalic.ttf");
	if (!FPlatformFileManager::Get().GetPlatformFile().FileExists(*Path))
		return; // 없으면 기본 폰트로 대체
	UFont* F = NewObject<UFont>(this, TEXT("TrainingNumFont"));
	F->FontCacheType = EFontCacheType::Runtime;
	F->LegacyFontSize = 15;
	F->GetMutableInternalCompositeFont().DefaultTypeface.AppendFont(
		TEXT("Default"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	NumFont = F;
}

UFont* ATrainingHUD::PickFont(const FString& Str) const
{
	if (NumFont)
	{
		for (const TCHAR C : Str)
			if (C >= 0x1100) // 한글/CJK 등은 Barlow에 글리프가 없음
				return HudFont;
		return NumFont;
	}
	return HudFont;
}

void ATrainingHUD::Text(const FString& Str, float X, float Y, const FLinearColor& Color, float Scale, int32 Align)
{
	const float S = Scale * UI * 2.0f; // 기본 글꼴이 작아서 배율 보정
	float W = 0.f, H = 0.f;
	GetTextSize(Str, W, H, PickFont(Str), S);
	if (Align == 1) X -= W * 0.5f;
	else if (Align == 2) X -= W;
	// 그림자로 가독성 확보
	DrawText(Str, FLinearColor(0.f, 0.f, 0.f, 0.75f), X + 2.f * UI, Y + 2.f * UI, PickFont(Str), S);
	DrawText(Str, Color, X, Y, PickFont(Str), S);
}

void ATrainingHUD::Panel(float X, float Y, float W, float H, const FLinearColor& Color)
{
	DrawRect(Color, X, Y, W, H);
}

void ATrainingHUD::Para(float X, float Y, float W, float H, float Skew, const FLinearColor& Color)
{
	if (!Canvas) return;
	const FVector2D P0(X + Skew, Y), P1(X + W, Y), P2(X + W - Skew, Y + H), P3(X, Y + H);
	FCanvasTriangleItem T1(P0, P1, P2, GWhiteTexture);
	T1.SetColor(Color);
	T1.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(T1);
	FCanvasTriangleItem T2(P0, P2, P3, GWhiteTexture);
	T2.SetColor(Color);
	T2.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(T2);
}

void ATrainingHUD::ParaOutline(float X, float Y, float W, float H, float Skew, const FLinearColor& Color, float Thick)
{
	const float T = Thick * UI;
	DrawLine(X + Skew, Y, X + W, Y, Color, T);
	DrawLine(X + W, Y, X + W - Skew, Y + H, Color, T);
	DrawLine(X + W - Skew, Y + H, X, Y + H, Color, T);
	DrawLine(X, Y + H, X + Skew, Y, Color, T);
}

void ATrainingHUD::Card(float X, float Y, float W, float H)
{
	Panel(X, Y, W, H, ColPanel);
	const float B = FMath::Max(1.f, UI);
	const FLinearColor Edge(ColAccent.R, ColAccent.G, ColAccent.B, 0.35f);
	Panel(X, Y, W, B, Edge);
	Panel(X, Y + H - B, W, B, Edge);
	Panel(X, Y + B, B, H - 2.f * B, Edge);
	Panel(X + W - B, Y + B, B, H - 2.f * B, Edge);
}

void ATrainingHUD::DrawHUD()
{
	Super::DrawHUD();

	const ATrainingRangeManager* M = Cast<ATrainingRangeManager>(
		UGameplayStatics::GetActorOfClass(this, ATrainingRangeManager::StaticClass()));
	if (!M || !Canvas)
		return;

	HudFont = GEngine->GetLargeFont();
	EnsureNumFont();
	UI = FMath::Clamp(Canvas->ClipY / 900.f, 0.7f, 2.0f);
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float Pad = 24.f * UI;
	const bool bRunning = M->State == ERangeState::Running;

	if (const ATPSPlayer* P = Cast<ATPSPlayer>(UGameplayStatics::GetPlayerPawn(this, 0)))
		if (P->GetDebugPunch() > 0)
			{ Text(P->GetDbgText(), 20.f * UI, H - 40.f * UI, FLinearColor::Yellow, 0.45f); Text(P->GetDbgText2(), 20.f * UI, H - 70.f * UI, FLinearColor::Yellow, 0.45f); }

	// ===== 플레이어 체력 / 피격 효과 (AI 봇) =====
	if (bRunning || M->State == ERangeState::Finished)
	{
		const float Since = GetWorld()->GetTimeSeconds() - M->LastDamageTime;
		if (Since < 0.5f)
		{
			const float Fl = 1.f - Since / 0.5f;
			Panel(0.f, 0.f, W, H, FLinearColor(0.8f, 0.f, 0.f, 0.28f * Fl));
		}
		// 피격 방향 표시: 화면 중심 주변에 공격자 쪽을 가리키는 빨간 부채꼴
		{
			const float AgeA = GetWorld()->GetTimeSeconds() - M->LastAttackerTime;
			APlayerController* PCx = GetOwningPlayerController();
			if (AgeA >= 0.f && AgeA < 1.4f && PCx)
			{
				FVector CamLoc; FRotator CamRot;
				PCx->GetPlayerViewPoint(CamLoc, CamRot);
				FVector To = M->LastAttackerLoc - CamLoc; To.Z = 0.f;
				const FVector CF = FRotator(0.f, CamRot.Yaw, 0.f).Vector();
				const float Ang = FMath::Atan2(FVector::DotProduct(To.GetSafeNormal(), FVector::CrossProduct(FVector::UpVector, CF)), FVector::DotProduct(To.GetSafeNormal(), CF));
				const float A = 1.f - AgeA / 1.4f;
				const float R0 = 170.f * UI, R1 = 215.f * UI, CxA = W * 0.5f, CyA = H * 0.5f;
				for (int32 k = -4; k <= 4; ++k)
				{
					const float a = Ang + k * 0.06f;
					DrawLine(CxA + FMath::Sin(a) * R0, CyA - FMath::Cos(a) * R0, CxA + FMath::Sin(a) * R1, CyA - FMath::Cos(a) * R1, FLinearColor(1.f, 0.15f, 0.15f, A), 4.f * UI);
				}
			}
		}
		// 봇 머리 위 체력 바 (화면에 보이고 다친 봇)
		if (APlayerController* PCb = GetOwningPlayerController())
			for (TActorIterator<ATrainingBot> It(GetWorld()); It; ++It)
			{
				const ATrainingBot* B = *It;
				if (!B->IsAlive() || B->GetHP() >= B->GetMaxHP()) continue;
				FVector2D SP;
				if (!PCb->ProjectWorldLocationToScreen(B->GetActorLocation() + FVector(0.f, 0.f, 120.f), SP)) continue;
				const float BWb = 70.f * UI, BHb = 7.f * UI, F = FMath::Clamp(static_cast<float>(B->GetHP()) / B->GetMaxHP(), 0.f, 1.f);
				Panel(SP.X - BWb * 0.5f, SP.Y, BWb, BHb, FLinearColor(0.f, 0.f, 0.f, 0.6f));
				Panel(SP.X - BWb * 0.5f, SP.Y, BWb * F, BHb, F < 0.4f ? ColRed : ColGold);
			}
		const float Frac = FMath::Clamp(M->PlayerHP / FMath::Max(M->MaxPlayerHP, 1.f), 0.f, 1.f);
		const float BW = 300.f * UI, BH = 14.f * UI, BX = Pad, BY = H - Pad - 70.f * UI;
		Text(TEXT("HP"), BX, BY - 30.f * UI, ColAccent, 0.5f);
		Text(FString::Printf(TEXT("%d"), FMath::CeilToInt(M->PlayerHP)), BX + BW, BY - 36.f * UI,
		     Frac < 0.3f ? ColRed : ColText, 0.8f, 2);
		Panel(BX, BY, BW, BH, FLinearColor(0.f, 0.f, 0.f, 0.55f));
		Panel(BX, BY, BW * Frac, BH, Frac < 0.3f ? ColRed : (Frac < 0.6f ? ColGold : ColGreen));
		if (M->BotKills > 0)
			Text(FString::Printf(TEXT("BOT KILLS %d"), M->BotKills), BX, BY + BH + 6.f * UI, ColDim, 0.45f);
	}

	// ===== v3 스타일: 라운드 바 + 기울어진 판 (Figma "HUD v3 / Round-bar style") =====
	{
		const float CX = W * 0.5f;
		const float TopY = 24.f * UI;
		const float Sk = 14.f * UI;
		const bool bLow = bRunning && M->TimeLeft < 10.f;

		// 가운데: 타이머 판 + 남은 시간 바 + 난이도 태그
		Para(CX - 100.f * UI, TopY, 200.f * UI, 64.f * UI, Sk, ColNavy);
		Text(FString::Printf(TEXT("%02d:%02d"), FMath::FloorToInt(M->TimeLeft) / 60, FMath::FloorToInt(M->TimeLeft) % 60),
		     CX, TopY + 3.f * UI, bLow ? ColRed : ColText, 1.25f, 1);
		const float Frac = M->SessionDuration > 0.f ? FMath::Clamp(M->TimeLeft / M->SessionDuration, 0.f, 1.f) : 0.f;
		Para(CX - 88.f * UI, TopY + 59.f * UI, 176.f * UI, 4.f * UI, 2.f * UI, FLinearColor(ColDim.R, ColDim.G, ColDim.B, 0.35f));
		if (Frac > 0.f)
			Para(CX - 88.f * UI, TopY + 59.f * UI, 176.f * UI * Frac, 4.f * UI, 2.f * UI, bLow ? ColGold : ColAccent);
		Para(CX - 50.f * UI, TopY + 68.f * UI, 100.f * UI, 20.f * UI, 6.f * UI, ColAccent);
		Text(M->GetDifficultyName(), CX, TopY + 69.f * UI, ColNavy.CopyWithNewOpacity(1.f), 0.42f, 1);

		// 좌: SCORE, 우: BEST (라운드 스코어처럼)
		const float PWd = 240.f * UI, PHt = 64.f * UI, Gap = 12.f * UI;
		const float LX = CX - 100.f * UI - Gap - PWd, RX = CX + 100.f * UI + Gap;
		Para(LX, TopY, PWd, PHt, Sk, ColNavy);
		ParaOutline(LX, TopY, PWd, PHt, Sk, ColAccent);
		Text(TEXT("SCORE"), LX + 36.f * UI, TopY + 6.f * UI, ColAccent, 0.42f);
		Text(FString::Printf(TEXT("%d"), M->Score), LX + 36.f * UI, TopY + 20.f * UI, ColText, 1.35f);
		Para(RX, TopY, PWd, PHt, Sk, ColNavy);
		Text(TEXT("BEST"), RX + 36.f * UI, TopY + 6.f * UI, ColGold, 0.42f);
		Text(FString::Printf(TEXT("%d"), M->BestScore), RX + 36.f * UI, TopY + 20.f * UI, ColText, 1.35f);

		// 정확도 / 헤드샷 칩
		const float ChipY = TopY + 68.f * UI;
		Para(LX + 40.f * UI, ChipY, 112.f * UI, 24.f * UI, 6.f * UI, FLinearColor(ColPanel.R, ColPanel.G, ColPanel.B, 0.8f));
		Text(TEXT("ACC"), LX + 58.f * UI, ChipY + 5.f * UI, ColDim, 0.36f);
		Text(FString::Printf(TEXT("%.0f%%"), M->GetAccuracy()), LX + 92.f * UI, ChipY + 2.f * UI, ColGreen, 0.5f);
		Para(LX + 160.f * UI, ChipY, 112.f * UI, 24.f * UI, 6.f * UI, FLinearColor(ColPanel.R, ColPanel.G, ColPanel.B, 0.8f));
		Text(TEXT("HS"), LX + 178.f * UI, ChipY + 5.f * UI, ColDim, 0.36f);
		Text(FString::Printf(TEXT("%d"), M->Headshots), LX + 208.f * UI, ChipY + 2.f * UI, ColText, 0.5f);
	}

	// 우상단: 킬피드 스타일 명중 알림
	{
		const float Since = GetWorld()->GetTimeSeconds() - M->LastHitTime;
		if (Since >= 0.f && Since < 1.4f)
		{
			const float A = Since > 1.0f ? 1.f - (Since - 1.0f) / 0.4f : 1.f;
			const float KW = 260.f * UI, KH = 36.f * UI, KX = W - 48.f * UI - KW, KY = 24.f * UI;
			FLinearColor Bg = ColNavy; Bg.A *= A;
			Para(KX, KY, KW, KH, 8.f * UI, Bg);
			if (M->bLastHitHead)
				ParaOutline(KX, KY, KW, KH, 8.f * UI, FLinearColor(ColAccent.R, ColAccent.G, ColAccent.B, A));
			FLinearColor L = M->bLastHitHead ? ColAccent : ColText; L.A = A;
			FLinearColor R = ColText; R.A = A;
			Text(M->bLastHitHead ? TEXT("HEADSHOT") : (M->LastHitPoints < 0 ? TEXT("DECOY") : TEXT("HIT")), KX + 30.f * UI, KY + 6.f * UI, L, 0.5f);
			Text(FString::Printf(TEXT("%+d"), M->LastHitPoints), KX + KW - 30.f * UI, KY + 4.f * UI, R, 0.6f, 2);
		}
	}

	// 하단 중앙: 콤보 다이아몬드 (궁극기 게이지 느낌)
	{
		const float CX = W * 0.5f, CY = H - 74.f * UI, R = 40.f * UI;
		const int32 Mult = M->GetMultiplier();
		const FLinearColor Edge = Mult > 1 ? ColGold : ColDim;
		const FVector2D Pt(CX, CY - R), Pr(CX + R, CY), Pb(CX, CY + R), Pl(CX - R, CY);
		FCanvasTriangleItem D1(Pt, Pr, Pb, GWhiteTexture); D1.SetColor(ColNavy); D1.BlendMode = SE_BLEND_Translucent; Canvas->DrawItem(D1);
		FCanvasTriangleItem D2(Pt, Pb, Pl, GWhiteTexture); D2.SetColor(ColNavy); D2.BlendMode = SE_BLEND_Translucent; Canvas->DrawItem(D2);
		DrawLine(Pt.X, Pt.Y, Pr.X, Pr.Y, Edge, 3.f * UI); DrawLine(Pr.X, Pr.Y, Pb.X, Pb.Y, Edge, 3.f * UI);
		DrawLine(Pb.X, Pb.Y, Pl.X, Pl.Y, Edge, 3.f * UI); DrawLine(Pl.X, Pl.Y, Pt.X, Pt.Y, Edge, 3.f * UI);
		Text(FString::Printf(TEXT("x%d"), Mult), CX, CY - 16.f * UI, Mult > 1 ? ColGold : ColDim, 1.1f, 1);
		Text(FString::Printf(TEXT("COMBO %d"), M->Streak), CX, CY + R + 6.f * UI, ColText, 0.42f, 1);
	}

	// 우하단: 탄약 판 (이탤릭 느낌의 큰 숫자 + 분할 칸)
	{
		const float AW = 300.f * UI, AH = 104.f * UI;
		const float AX = W - 48.f * UI - AW, AY = H - 40.f * UI - AH;
		Para(AX, AY, AW, AH, 22.f * UI, ColNavy);
		const ATPSPlayer* WP = Cast<ATPSPlayer>(GetOwningPawn());
		FString WName = TEXT("RIFLE");
		if (WP)
		{
			const ATPSPlayer::FGunStats& GSt = WP->CurStats();
			WName = GSt.Name;
			if (GSt.bAuto) WName += WP->bAutoMode ? TEXT("  AUTO") : TEXT("  SEMI");
			else if (GSt.Bolt <= 0.f) WName += TEXT("  SEMI");
			else WName += TEXT("  BOLT");
			if (GSt.Bolt > 0.f && WP->GetBoltFrac() < 1.f)
			{
				Panel(AX + 30.f * UI, AY - 10.f * UI, AW - 60.f * UI, 5.f * UI, FLinearColor(1.f, 1.f, 1.f, 0.15f));
				Panel(AX + 30.f * UI, AY - 10.f * UI, (AW - 60.f * UI) * WP->GetBoltFrac(), 5.f * UI, ColGold);
				Text(TEXT("BOLT"), AX + 30.f * UI, AY - 34.f * UI, ColGold, 0.42f);
			}
			else if (GSt.bAuto)
				Text(FString::Printf(TEXT("%s : 연발/단발"), *FTrainingInput::KeyLabel(ETrainingAction::FireMode)), AX + 30.f * UI, AY - 28.f * UI, ColDim, 0.4f);
		}
		Text(WName, AX + AW - 40.f * UI, AY + 8.f * UI, ColAccent, 0.42f, 2);
		const bool bEmpty = M->Ammo == 0;
		if (M->bReloading)
			Text(TEXT("RELOADING"), AX + 56.f * UI, AY + 24.f * UI, ColRed, 1.3f);
		else
		{
			const FString Num = FString::Printf(TEXT("%02d"), M->Ammo);
			Text(Num, AX + 56.f * UI, AY + 14.f * UI, bEmpty ? ColRed : ColText, 2.3f);
			float NW = 0.f, NH = 0.f;
			GetTextSize(Num, NW, NH, PickFont(Num), 2.3f * UI * 2.0f);
			Text(FString::Printf(TEXT("/%d"), M->MagazineSize), AX + 56.f * UI + NW + 6.f * UI, AY + 44.f * UI, ColDim, 0.7f);
		}
		const int32 Pips = FMath::Max(1, M->MagazineSize);
		const float SegW = 16.f * UI, SegGap = 3.f * UI;
		const bool bLow = static_cast<float>(M->Ammo) / Pips < 0.3f;
		for (int32 i = 0; i < Pips; ++i)
			Para(AX + 44.f * UI + i * (SegW + SegGap), AY + AH - 18.f * UI, SegW, 8.f * UI, 3.f * UI,
			     i < M->Ammo ? (bLow ? ColGold : ColAccent) : FLinearColor(ColDim.R, ColDim.G, ColDim.B, 0.4f));
	}

	// 조준점 바로 아래: 남은 탄약
	{
		const ATPSPlayer* AP = Cast<ATPSPlayer>(GetOwningPawn());
		const bool bArmed = AP && !AP->IsHolstered() && !AP->IsInventoryOpen();
		if (bArmed && !UGameplayStatics::IsGamePaused(this))
		{
			const bool bAimed = AP->IsSightAiming() || AP->IsZoomed();
			const FLinearColor C = M->bReloading || M->Ammo <= 2 ? ColRed : ColText;
			if (!bAimed)
				Text(M->bReloading ? TEXT("RELOAD") : FString::Printf(TEXT("%d"), M->Ammo), W * 0.5f, H * 0.5f + 46.f * UI, C, 0.6f, 1);
		}
	}

	// ================= 킬 피드 (오른쪽 위) =================
	{
		const float Now = GetWorld()->GetTimeSeconds();
		float Y = H * 0.17f;
		for (const ATrainingRangeManager::FKillEntry& E : M->KillFeed)
		{
			const float Age = Now - E.Time;
			if (Age > 5.f) continue;
			const float A = Age > 4.f ? 5.f - Age : 1.f;
			const float EW = 250.f * UI, EH = 30.f * UI, EX = W - Pad - EW;
			Panel(EX, Y, EW, EH, FLinearColor(0.f, 0.f, 0.f, 0.5f * A));
			Panel(EX, Y, 4.f * UI, EH, FLinearColor(E.bHead ? ColRed.R : ColText.R, E.bHead ? ColRed.G : ColText.G, E.bHead ? ColRed.B : ColText.B, A));
			Text(FString::Printf(TEXT("%s%s"), E.bHead ? TEXT("HEADSHOT  ") : TEXT(""), *E.Text), EX + 14.f * UI, Y + 3.f * UI, FLinearColor(1.f, 1.f, 1.f, A), 0.42f);
			Text(FString::Printf(TEXT("+%d"), E.Pts), EX + EW - 60.f * UI, Y + 3.f * UI, FLinearColor(ColGold.R, ColGold.G, ColGold.B, A), 0.42f);
			Y += EH + 6.f * UI;
		}
	}

	// ================= 중앙: 히트마커 =================
	{
		const float Since = GetWorld()->GetTimeSeconds() - M->LastHitTime;
		if (Since >= 0.f && Since < 0.2f)
		{
			const FLinearColor C = M->bLastHitHead ? ColRed : FLinearColor::White;
			const float MX = W * 0.5f, MY = H * 0.5f, R = 14.f * UI, G = 5.f * UI;
			DrawLine(MX - R, MY - R, MX - G, MY - G, C, 3.f);
			DrawLine(MX + R, MY - R, MX + G, MY - G, C, 3.f);
			DrawLine(MX - R, MY + R, MX - G, MY + G, C, 3.f);
			DrawLine(MX + R, MY + R, MX + G, MY + G, C, 3.f);
		}
	}

	// ================= 시작 / 결과 (v3 스타일) =================
	const float CXm = W * 0.5f;
	const ATPSPlayer* ScP = Cast<ATPSPlayer>(GetOwningPawn());
	const bool bScoped = ScP && (ScP->IsScopeAiming() || ScP->IsSightAiming());   // 스코프 중에는 안내 배너를 숨김
	if (M->State == ERangeState::Ready && !bScoped)
	{
		const float PW = 660.f * UI, PH = 84.f * UI, PX = CXm - PW * 0.5f, PY = H * 0.18f;
		Para(PX, PY, PW, PH, 18.f * UI, ColNavy);
		ParaOutline(PX, PY, PW, PH, 18.f * UI, ColAccent);
		Text(FString::Printf(TEXT("%s 키로 훈련 시작"), *FTrainingInput::KeyLabel(ETrainingAction::Start).ToUpper()), CXm, PY + 8.f * UI, ColText, 1.3f, 1);
		Text(FString::Printf(TEXT("방향키 / F1~F3 : 난이도     %s : 재장전     %s : 무기 해제     %s : 도움말     ESC : 설정"), *FTrainingInput::KeyLabel(ETrainingAction::Reload), *FTrainingInput::KeyLabel(ETrainingAction::Holster), *FTrainingInput::KeyLabel(ETrainingAction::Help)) + FString::Printf(TEXT("     %s : 교전 맵"), *FTrainingInput::KeyLabel(ETrainingAction::Combat)), CXm, PY + 56.f * UI, ColDim, 0.5f, 1);

		// 난이도 칩 (선택 = 레드 채움)
		const TCHAR* Names[3] = {TEXT("EASY"), TEXT("NORMAL"), TEXT("HARD")};
		const float ChipW = 130.f * UI, ChipH = 38.f * UI, ChipGap = 10.f * UI;
		const float RowW = ChipW * 3 + ChipGap * 2, RX0 = CXm - RowW * 0.5f, RY = PY + PH + 14.f * UI;
		for (int32 i = 0; i < 3; ++i)
		{
			const bool bOn = static_cast<int32>(M->Difficulty) == i;
			const float X = RX0 + i * (ChipW + ChipGap);
			Para(X, RY, ChipW, ChipH, 10.f * UI, bOn ? ColAccent : ColNavy);
			Text(Names[i], X + ChipW * 0.5f + 4.f * UI, RY + 5.f * UI, bOn ? ColNavy.CopyWithNewOpacity(1.f) : ColDim, 0.7f, 1);
		}
	}
	else if (M->State == ERangeState::Finished)
	{
		const float PW = 440.f * UI, PH = 452.f * UI;
		const float PX = CXm - PW * 0.5f, PY = H * 0.5f - PH * 0.5f - 30.f * UI;
		Para(PX, PY, PW, PH, 34.f * UI, ColNavy);
		ParaOutline(PX, PY, PW, PH, 34.f * UI, ColAccent);
		const FString Grade = M->GetGrade();
		Text(M->bPlayerDied ? TEXT("YOU DIED") : M->IsCombat() ? TEXT("COMBAT COMPLETE") : TEXT("TRAINING COMPLETE"), CXm, PY + 24.f * UI, M->bPlayerDied ? ColRed : ColAccent, 0.6f, 1);
		Text(Grade, CXm, PY + 56.f * UI, Grade == TEXT("S") ? ColGold : (Grade == TEXT("C") ? ColRed : ColGreen), 4.2f, 1);
		Text(FString::Printf(TEXT("SCORE %d"), M->Score), CXm, PY + 200.f * UI, ColText, 1.4f, 1);
		const float CW = (PW - 130.f * UI) / 3.f, SX = PX + 72.f * UI, SY = PY + 262.f * UI;
		const FString L[3] = {TEXT("ACC"), TEXT("BEST COMBO"), TEXT("HS")};
		const FString Vs[3] = {FString::Printf(TEXT("%.0f%%"), M->GetAccuracy()), FString::Printf(TEXT("%d"), M->BestStreak), FString::Printf(TEXT("%d"), M->Headshots)};
		const FLinearColor Cs[3] = {ColGreen, ColGold, ColText};
		for (int32 i = 0; i < 3; ++i)
		{
			Text(L[i], SX + CW * i, SY, ColDim, 0.42f);
			Text(Vs[i], SX + CW * i, SY + 18.f * UI, Cs[i], 0.9f);
		}
		if (M->RecentScores.Num() > 0)
		{
			FString Recent = TEXT("RECENT  ");
			for (int32 i = 0; i < M->RecentScores.Num(); ++i)
				Recent += FString::Printf(TEXT("%s%d"), i ? TEXT("  /  ") : TEXT(""), M->RecentScores[i]);
			Text(Recent, CXm, PY + 334.f * UI, ColDim, 0.5f, 1);
		}
		if (M->IsCombat())
		{
			const int32 Sec = FMath::Max(0, FMath::RoundToInt(M->CombatDuration - M->TimeLeft));
			Text(FString::Printf(TEXT("KILLS %d    SURVIVED %d:%02d    DAMAGE TAKEN %d"), M->BotKills, Sec / 60, Sec % 60, FMath::RoundToInt(M->DamageTaken)),
			     CXm, PY + 358.f * UI, ColText, 0.5f, 1);
		}
		Para(CXm - 130.f * UI, PY + PH - 64.f * UI, 260.f * UI, 40.f * UI, 10.f * UI, ColAccent);
		Text(FString::Printf(TEXT("%s 키로 다시 시작"), *FTrainingInput::KeyLabel(ETrainingAction::Start).ToUpper()), CXm + 4.f * UI, PY + PH - 58.f * UI, ColNavy.CopyWithNewOpacity(1.f), 0.7f, 1);
	}

	// ================= 일시정지 =================
	if (UGameplayStatics::IsGamePaused(this) && !M->bMenuOpen)
	{
		Panel(0.f, 0.f, W, H, FLinearColor(0.f, 0.f, 0.f, 0.5f));
		Para(CXm - 220.f * UI, H * 0.40f, 440.f * UI, 150.f * UI, 26.f * UI, ColNavy);
		ParaOutline(CXm - 220.f * UI, H * 0.40f, 440.f * UI, 150.f * UI, 26.f * UI, ColGold);
		Text(TEXT("PAUSED"), CXm, H * 0.40f + 14.f * UI, ColGold, 2.6f, 1);
		Text(FString::Printf(TEXT("%s : 계속하기"), *FTrainingInput::KeyLabel(ETrainingAction::Pause)), CXm, H * 0.40f + 104.f * UI, ColText, 0.7f, 1);
	}

	// ================= 도움말 (H) / 키 힌트 =================
	if (M->bShowHelp && !bScoped && !(Cast<ATPSPlayer>(GetOwningPawn()) && Cast<ATPSPlayer>(GetOwningPawn())->IsInventoryOpen()))
	{
		const FString Lines[] = {
			TEXT("CONTROLS"),
			TEXT("WASD / 마우스  :  이동 / 시점"),
			TEXT("좌클릭  :  발사      우클릭 길게  :  견착      우클릭 짧게  :  스코프"),
			FString::Printf(TEXT("%s  :  재장전      %s  :  무기 해제/장착      %s  :  왼쪽 어깨 무기      %s  :  오른쪽 어깨 무기"),
				*FTrainingInput::KeyLabel(ETrainingAction::Reload), *FTrainingInput::KeyLabel(ETrainingAction::Holster),
				*FTrainingInput::KeyLabel(ETrainingAction::Slot1), *FTrainingInput::KeyLabel(ETrainingAction::Slot2)),
			FString::Printf(TEXT("%s / %s  :  기울이기      %s  :  앉기(누르는 동안)      %s  :  엎드리기      %s  :  1인칭/3인칭      %s  :  어깨 전환      %s + W  :  달리기"),
				*FTrainingInput::KeyLabel(ETrainingAction::LeanLeft), *FTrainingInput::KeyLabel(ETrainingAction::LeanRight),
				*FTrainingInput::KeyLabel(ETrainingAction::Crouch), *FTrainingInput::KeyLabel(ETrainingAction::Prone),
				*FTrainingInput::KeyLabel(ETrainingAction::View), *FTrainingInput::KeyLabel(ETrainingAction::Swap), *FTrainingInput::KeyLabel(ETrainingAction::Sprint)),
			FString::Printf(TEXT("%s  :  시작      방향키 / F1~F3  :  난이도      %s  :  일시정지      %s  :  도움말      ESC  :  설정"),
				*FTrainingInput::KeyLabel(ETrainingAction::Start), *FTrainingInput::KeyLabel(ETrainingAction::Pause),
				*FTrainingInput::KeyLabel(ETrainingAction::Help)),
			FString::Printf(TEXT("%s  :  무기 슬롯 창(우클릭 버리기)      %s  :  줍기      휠  :  무기 교체      %s  :  단발/연발      %s  :  교전 맵 입장/복귀"),
				*FTrainingInput::KeyLabel(ETrainingAction::Inventory), *FTrainingInput::KeyLabel(ETrainingAction::Pickup),
				*FTrainingInput::KeyLabel(ETrainingAction::FireMode), *FTrainingInput::KeyLabel(ETrainingAction::Combat)),
			TEXT("황금 표적  :  점수 x3, 시간 +3초      파란 미끼  :  -100점 (쏘지 마세요)")
		};
		const float LH = 26.f * UI;
		const float PW = 800.f * UI, PH = LH * (UE_ARRAY_COUNT(Lines) + 1);
		const float PX = 48.f * UI, PY = H - PH - 40.f * UI;
		Para(PX, PY, PW, PH, 14.f * UI, ColNavy);
		ParaOutline(PX, PY, PW, PH, 14.f * UI, ColAccent);
		float Y = PY + 8.f * UI;
		bool bFirst = true;
		for (const FString& L : Lines)
		{
			Text(L, PX + 36.f * UI, Y, bFirst ? ColAccent : ColText, bFirst ? 0.65f : 0.55f);
			Y += LH;
			bFirst = false;
		}
	}
	else
	{
		// 키캡 힌트
		const FString Keys[3] = {FTrainingInput::KeyLabel(ETrainingAction::Help), FTrainingInput::KeyLabel(ETrainingAction::Pause), FTrainingInput::KeyLabel(ETrainingAction::Reload)};
		const TCHAR* Labels[3] = {TEXT("도움말"), TEXT("일시정지"), TEXT("재장전")};
		const float Cap = 24.f * UI, Y = H - 40.f * UI - Cap;
		float X = 48.f * UI;
		for (int32 i = 0; i < 3; ++i)
		{
			const float B = FMath::Max(1.f, 1.5f * UI);
			Panel(X, Y, Cap, B, ColDim); Panel(X, Y + Cap - B, Cap, B, ColDim);
			Panel(X, Y, B, Cap, ColDim); Panel(X + Cap - B, Y, B, Cap, ColDim);
			Text(Keys[i], X + Cap * 0.5f, Y + 1.f * UI, ColText, 0.45f, 1);
			Text(Labels[i], X + Cap + 8.f * UI, Y + 3.f * UI, ColDim, 0.4f);
			float TW = 0.f, TH = 0.f;
			GetTextSize(FString(Labels[i]), TW, TH, HudFont, 0.4f * UI * 2.0f);
			X += Cap + 8.f * UI + TW + 20.f * UI;
		}
	}

	// ================= 설정 메뉴 (ESC) : PUBG식 감도 + 키 설정 =================
	if (M->bMenuOpen)
	{
		Panel(0.f, 0.f, W, H, FLinearColor(0.f, 0.f, 0.f, 0.65f));
		const float RowH = 29.f * UI;
		const float PW = 760.f * UI, PH = (78.f + 40.f + 52.f) * UI + ATrainingRangeManager::MenuRowCount * RowH;
		const float PX = CXm - PW * 0.5f, PY = H * 0.5f - PH * 0.5f;
		Para(PX, PY, PW, PH, 24.f * UI, ColNavy);
		ParaOutline(PX, PY, PW, PH, 24.f * UI, ColAccent);
		Text(TEXT("SETTINGS"), PX + 50.f * UI, PY + 14.f * UI, ColAccent, 1.1f);
		Text(TEXT("감도 (기본 50 · 수직 배율 1.00)"), PX + PW - 40.f * UI, PY + 24.f * UI, ColDim, 0.45f, 2);

		const float Base = PY + 78.f * UI;
		auto RowY = [&](int32 R) { return Base + R * RowH + (R >= 4 ? 40.f * UI : 0.f); };
		Text(TEXT("SENSITIVITY"), PX + 50.f * UI, Base - 24.f * UI, ColDim, 0.4f);
		Text(TEXT("KEY BINDINGS"), PX + 50.f * UI, RowY(4) - 24.f * UI, ColDim, 0.4f);

		// 마우스: 행에 올리면 선택, 슬라이더 클릭/드래그로 값 조절, 키 행 클릭 = 키 변경, 복원 행 클릭 = 기본값
		float MouseX = -1.f, MouseY = -1.f;
		const APlayerController* MPC = GetOwningPlayerController();
		if (MPC) MPC->GetMousePosition(MouseX, MouseY);
		const bool bLmb = MPC && MPC->IsInputKeyDown(EKeys::LeftMouseButton);
		static bool bPrevLmb = false;
		const bool bLmbEdge = bLmb && !bPrevLmb;
		bPrevLmb = bLmb;
		ATrainingRangeManager* MM = const_cast<ATrainingRangeManager*>(M);
		const TCHAR* SensLabels[4] = {TEXT("일반 감도"), TEXT("조준 감도 (우클릭 길게)"), TEXT("스코프 감도 (우클릭 짧게)"), TEXT("수직 감도 배율")};
		const float SensVals[4] = {FTrainingInput::General, FTrainingInput::Aim, FTrainingInput::Scope, FTrainingInput::Vertical};
		for (int32 R = 0; R < ATrainingRangeManager::MenuRowCount; ++R)
		{
			const float Y = RowY(R);
			if (!M->bCapturingKey && MouseX >= PX + 28.f * UI && MouseX <= PX + PW - 28.f * UI && MouseY >= Y - 2.f * UI && MouseY <= Y + RowH - 6.f * UI)
			{
				if (!bLmb || R < 4) MM->MenuRow = R;
				if (bLmbEdge && R >= 4) { MM->MenuRow = R; MM->MenuActivate(); }
			}
			const bool bSel = M->MenuRow == R;
			if (bSel)
			{
				Para(PX + 28.f * UI, Y - 2.f * UI, PW - 56.f * UI, RowH - 4.f * UI, 8.f * UI, FLinearColor(ColAccent.R, ColAccent.G, ColAccent.B, 0.22f));
				Panel(PX + 36.f * UI, Y, 4.f * UI, RowH - 8.f * UI, ColAccent);
			}
			const FLinearColor LabelCol = bSel ? ColText : ColDim;
			const float ValX = PX + PW - 50.f * UI;
			if (R < 4)
			{
				Text(SensLabels[R], PX + 54.f * UI, Y + 2.f * UI, LabelCol, 0.5f);
				const bool bVert = R == 3;
				const float V = SensVals[R];
				const float Frac = bVert ? (V - 0.5f) / 1.5f : V / 100.f;
				const float TrW = 220.f * UI, TrX = ValX - 70.f * UI - TrW;
				if (bLmb && !M->bCapturingKey && MouseX >= TrX - 14.f * UI && MouseX <= TrX + TrW + 14.f * UI && MouseY >= Y - 2.f * UI && MouseY <= Y + RowH - 6.f * UI)
				{
					const float F = FMath::Clamp((MouseX - TrX) / TrW, 0.f, 1.f);
					float& Ref = R == 0 ? FTrainingInput::General : (R == 1 ? FTrainingInput::Aim : (R == 2 ? FTrainingInput::Scope : FTrainingInput::Vertical));
					Ref = bVert ? FMath::RoundToFloat((0.5f + F * 1.5f) * 100.f) / 100.f : FMath::RoundToFloat(F * 100.f);
					MM->MenuRow = R;
				}
				Panel(TrX, Y + 12.f * UI, TrW, 5.f * UI, FLinearColor(ColDim.R, ColDim.G, ColDim.B, 0.35f));
				Panel(TrX, Y + 12.f * UI, TrW * FMath::Clamp(Frac, 0.f, 1.f), 5.f * UI, bSel ? ColAccent : ColDim);
				Text(bVert ? FString::Printf(TEXT("%.2f"), V) : FString::Printf(TEXT("%.0f"), V), ValX, Y, bSel ? ColText : ColDim, 0.7f, 2);
			}
			else if (R < 4 + static_cast<int32>(ETrainingAction::Count))
			{
				const ETrainingAction Act = static_cast<ETrainingAction>(R - 4);
				Text(FTrainingInput::ActionLabel(Act), PX + 54.f * UI, Y + 2.f * UI, LabelCol, 0.5f);
				if (bSel && M->bCapturingKey)
					Text(TEXT("키를 누르세요...  (ESC 취소)"), ValX, Y + 2.f * UI, ColGold, 0.5f, 2);
				else
					Text(FTrainingInput::KeyLabel(Act).ToUpper(), ValX, Y, bSel ? ColText : ColDim, 0.7f, 2);
			}
			else
			{
				Text(TEXT("기본값으로 복원"), PX + 54.f * UI, Y + 2.f * UI, bSel ? ColGold : ColDim, 0.5f);
			}
		}
		Text(TEXT("마우스 : 슬라이더 드래그/클릭     상하 좌우 : 선택/조절     Enter : 키 변경     ESC : 저장 후 닫기"), CXm, PY + PH - 34.f * UI, ColDim, 0.45f, 1);
	}

	// 훈련장 Ready 화면: 교전 맵 입장 안내 버튼
	if (!M->IsCombat() && M->State == ERangeState::Ready && !bScoped && !UGameplayStatics::IsGamePaused(this))
	{
		const float BW = 360.f * UI, BH = 46.f * UI, BX = CXm - BW * 0.5f, BY = H * 0.18f + 84.f * UI + 78.f * UI;
		Para(BX, BY, BW, BH, 14.f * UI, ColNavy);
		ParaOutline(BX, BY, BW, BH, 14.f * UI, ColGold);
		Text(FString::Printf(TEXT("%s  :  교전 맵 입장"), *FTrainingInput::KeyLabel(ETrainingAction::Combat).ToUpper()), CXm, BY + 9.f * UI, ColGold, 0.95f, 1);
	}
	if (M->IsCombat() && M->State == ERangeState::Finished)
		Text(FString::Printf(TEXT("%s : 훈련장으로 복귀"), *FTrainingInput::KeyLabel(ETrainingAction::Combat)), CXm, H * 0.9f, ColGold, 0.7f, 1);
	if (M->IsCombat() && M->State == ERangeState::Running)
		Text(FString::Printf(TEXT("COMBAT ZONE   -   %s : 훈련장으로 복귀"), *FTrainingInput::KeyLabel(ETrainingAction::Combat)), W * 0.5f, H * 0.115f, ColAccent, 0.5f, 1);

	// ================= AR 가늠자 (홀로그램 조준경) =================
	if (const ATPSPlayer* SP = Cast<ATPSPlayer>(GetOwningPawn()))
		if (SP->IsSightAiming())
		{
			const float Cx = W * 0.5f, Cy = H * 0.5f, R = 190.f * UI;
			const float Bs = FMath::Clamp(SP->GetScopeBlend() * 1.15f - 0.15f, 0.f, 1.f);
			const FLinearColor Housing(0.02f, 0.02f, 0.025f, 0.8f * Bs), Ret(1.f, 0.18f, 0.18f, 0.95f * Bs);
			// 조준경 하우징 (창 바깥은 어둡게)
			Panel(0.f, 0.f, W, Cy - R, Housing);
			Panel(0.f, Cy + R, W, H - Cy - R, Housing);
			Panel(0.f, Cy - R, Cx - R * 1.6f, R * 2.f, Housing);
			Panel(Cx + R * 1.6f, Cy - R, W - Cx - R * 1.6f, R * 2.f, Housing);
			Panel(Cx - R * 1.6f, Cy - R, 5.f * UI, R * 2.f, FLinearColor(0.f, 0.f, 0.f, 1.f));
			Panel(Cx + R * 1.6f - 5.f * UI, Cy - R, 5.f * UI, R * 2.f, FLinearColor(0.f, 0.f, 0.f, 1.f));
			Panel(Cx - R * 1.6f, Cy - R, R * 3.2f, 5.f * UI, FLinearColor(0.f, 0.f, 0.f, 1.f));
			Panel(Cx - R * 1.6f, Cy + R - 5.f * UI, R * 3.2f, 5.f * UI, FLinearColor(0.f, 0.f, 0.f, 1.f));
			// 레티클: 링 + 중앙 점 + 십자 눈금
			const float Rr = 80.f * UI;
			for (int32 k = 0; k < 48; ++k)
			{
				const float a0 = k * 2.f * PI / 48.f, a1 = (k + 1) * 2.f * PI / 48.f;
				DrawLine(Cx + FMath::Cos(a0) * Rr, Cy + FMath::Sin(a0) * Rr, Cx + FMath::Cos(a1) * Rr, Cy + FMath::Sin(a1) * Rr, Ret, 2.f * UI);
			}
			Panel(Cx - 2.5f * UI, Cy - 2.5f * UI, 5.f * UI, 5.f * UI, Ret);
			Panel(Cx - 1.f * UI, Cy - Rr - 12.f * UI, 2.f * UI, 12.f * UI, Ret);
			Panel(Cx - 1.f * UI, Cy + Rr, 2.f * UI, 12.f * UI, Ret);
			Panel(Cx - Rr - 12.f * UI, Cy - 1.f * UI, 12.f * UI, 2.f * UI, Ret);
			Panel(Cx + Rr, Cy - 1.f * UI, 12.f * UI, 2.f * UI, Ret);
		}

	// ================= SR/DMR 스코프 (HUD에서 직접 그려 탄 수가 위에 보이게) =================
	if (const ATPSPlayer* SC = Cast<ATPSPlayer>(GetOwningPawn()))
		if (SC->IsScopeAiming() && SC->CurStats().bOverlay)
		{
			const float Cx = W * 0.5f, Cy = H * 0.5f, R = FMath::Min(W, H) * 0.46f;
			const float Bl = FMath::Clamp(SC->GetScopeBlend() * 1.15f - 0.15f, 0.f, 1.f);   // 확대가 끝나갈수록 스코프 화면이 짙어짐
			const FLinearColor Blk(0.f, 0.f, 0.f, Bl);
			// 숨 참기 게이지 (스코프 아래 중앙)
			{
				const float BW = 220.f * UI, BH = 6.f * UI, BX = Cx - BW * 0.5f, BY = Cy + R + 14.f * UI;
				const float Br = SC->GetBreath();
				const bool bHold = SC->IsBreathHeld();
				const FLinearColor BC = Br < 0.25f ? ColRed : (bHold ? ColGold : ColText);
				Panel(BX, BY, BW, BH, FLinearColor(0.f, 0.f, 0.f, 0.55f * Bl));
				Panel(BX, BY, BW * Br, BH, FLinearColor(BC.R, BC.G, BC.B, Bl));
				Text(FString::Printf(TEXT("%s : 숨 참기"), *FTrainingInput::KeyLabel(ETrainingAction::Sprint)), Cx, BY + 12.f * UI, FLinearColor(BC.R, BC.G, BC.B, Bl), 0.4f, 1);
			}
			// 원 바깥을 가로 띠로 채워 어둡게
			const float Step = 3.f;
			for (float y = 0.f; y < H; y += Step)
			{
				const float dy = FMath::Abs((y + Step * 0.5f) - Cy);
				if (dy >= R) { Panel(0.f, y, W, Step, Blk); continue; }
				const float hw = FMath::Sqrt(R * R - dy * dy);
				Panel(0.f, y, Cx - hw, Step, Blk);
				Panel(Cx + hw, y, W - (Cx + hw), Step, Blk);
			}
			for (int32 k = 0; k < 96; ++k)
			{
				const float a0 = k * 2.f * PI / 96.f, a1 = (k + 1) * 2.f * PI / 96.f;
				DrawLine(Cx + FMath::Cos(a0) * R, Cy + FMath::Sin(a0) * R, Cx + FMath::Cos(a1) * R, Cy + FMath::Sin(a1) * R, FLinearColor(0.f, 0.f, 0.f, Bl), 6.f * UI);
			}
			// 레티클: 가는 십자 + 중앙 틈 + 밀 도트
			const FLinearColor Rt(0.02f, 0.02f, 0.02f, 0.95f * Bl);
			const float Gap = 14.f * UI;
			DrawLine(Cx - R, Cy, Cx - Gap, Cy, Rt, 1.5f * UI); DrawLine(Cx + Gap, Cy, Cx + R, Cy, Rt, 1.5f * UI);
			DrawLine(Cx, Cy - R, Cx, Cy - Gap, Rt, 1.5f * UI); DrawLine(Cx, Cy + Gap, Cx, Cy + R, Rt, 1.5f * UI);
			for (int32 d = 1; d <= 5; ++d)
			{
				const float o = d * 34.f * UI;
				Panel(Cx + o - 1.5f * UI, Cy - 3.f * UI, 3.f * UI, 6.f * UI, Rt); Panel(Cx - o - 1.5f * UI, Cy - 3.f * UI, 3.f * UI, 6.f * UI, Rt);
				Panel(Cx - 3.f * UI, Cy + o - 1.5f * UI, 6.f * UI, 3.f * UI, Rt);
			}
			Panel(Cx - 1.5f * UI, Cy - 1.5f * UI, 3.f * UI, 3.f * UI, FLinearColor(1.f, 0.1f, 0.1f, Bl));
		}

	// ================= 조준 중 탄 수 (스코프/가늠자 위에 그려 항상 보이게) =================
	if (const ATPSPlayer* AP2 = Cast<ATPSPlayer>(GetOwningPawn()))
		if (!AP2->IsHolstered() && !AP2->IsInventoryOpen() && !M->bLobby && !UGameplayStatics::IsGamePaused(this) && (AP2->IsSightAiming() || AP2->IsZoomed()))
		{
			const ATPSPlayer::FGunStats& G = AP2->CurStats();
			const FLinearColor C = M->bReloading || M->Ammo <= 2 ? ColRed : ColText;
			const float Ay = H * 0.80f;
			Panel(W * 0.5f - 120.f * UI, Ay - 6.f * UI, 240.f * UI, 74.f * UI, FLinearColor(0.f, 0.f, 0.f, 0.7f));
			Text(M->bReloading ? TEXT("RELOADING") : FString::Printf(TEXT("%d"), M->Ammo), W * 0.5f - 20.f * UI, Ay, C, M->bReloading ? 1.0f : 1.8f, 2);
			Text(FString::Printf(TEXT("/ %d"), M->MagazineSize), W * 0.5f - 10.f * UI, Ay + 22.f * UI, ColDim, 0.8f);
			Text(G.bAuto ? (AP2->bAutoMode ? TEXT("AUTO") : TEXT("SEMI")) : G.Name, W * 0.5f + 76.f * UI, Ay + 2.f * UI, ColGold, 0.6f, 1);
			if (G.Bolt > 0.f && AP2->GetBoltFrac() < 1.f)
				Panel(W * 0.5f - 110.f * UI, Ay + 66.f * UI, 220.f * UI * AP2->GetBoltFrac(), 4.f * UI, ColGold);
		}

	// ================= 무기 슬롯 창 (Tab) / 줍기 안내 =================
	if (ATPSPlayer* P = Cast<ATPSPlayer>(GetOwningPawn()))
	{
		if (P->IsInventoryOpen())
		{
			float MX = -1.f, MY = -1.f;
			if (APlayerController* PC = GetOwningPlayerController()) PC->GetMousePosition(MX, MY);
			Panel(0.f, 0.f, W, H, FLinearColor(0.f, 0.f, 0.f, 0.9f));
			// 제목
			Text(TEXT("WEAPONS"), CXm, H * 0.5f - 290.f * UI, ColText, 2.4f, 1);
			Panel(CXm - 60.f * UI, H * 0.5f - 196.f * UI, 120.f * UI, 3.f * UI, ColAccent);
			const FString Names[2] = {ATPSPlayer::StatsOf(P->GetWeaponType(0)).Full, ATPSPlayer::StatsOf(P->GetWeaponType(1)).Full};
			const FString Sides[2] = {TEXT("왼쪽 어깨"), TEXT("오른쪽 어깨")};
			auto Detail = [&](int32 Slot) { const ATPSPlayer::FGunStats& G = ATPSPlayer::StatsOf(P->GetWeaponType(Slot)); return FString::Printf(TEXT("%s  /  %d발  /  %s"), G.Name, G.Mag, G.bAuto ? TEXT("연발+단발") : (G.Bolt > 0.f ? TEXT("볼트액션") : TEXT("단발"))); };
			const ETrainingAction Keys[2] = {ETrainingAction::Slot1, ETrainingAction::Slot2};
			const float SW = 300.f * UI, SH = 230.f * UI, Gap = 36.f * UI;
			const float SY = H * 0.5f - 150.f * UI;
			int32 Hover = -1;
			for (int32 i = 0; i < 2; ++i)
			{
				const float SX = CXm - SW - Gap * 0.5f + i * (SW + Gap);
				const bool bHas = P->HasGun(i);
				const bool bHov = bHas && MX >= SX && MX <= SX + SW && MY >= SY && MY <= SY + SH;
				if (bHov) Hover = i;
				const bool bActive = P->GetActiveSlotIdx() == i;
				const FLinearColor Edge = bHov ? ColAccent : (bActive ? ColGreen : ColDim.CopyWithNewOpacity(0.6f));
				Para(SX, SY, SW, SH, 22.f * UI, bHov ? Srgb(40, 22, 30, 0.95f) : ColNavy);
				ParaOutline(SX, SY, SW, SH, 22.f * UI, Edge, bHov ? 3.f : 2.f);
				// 슬롯 번호
				Text(*FTrainingInput::KeyLabel(Keys[i]).ToUpper(), SX + 40.f * UI, SY + 14.f * UI, bHas ? ColGold : ColDim, 2.2f);
				if (bHas)
				{
					// 총 모양 아이콘 (단순 도형)
					const int32 WT = P->GetWeaponType(i);
					const float K = WT == 0 ? 1.f : (WT == 1 ? 0.86f : 0.72f);
					const float IX = SX + SW * 0.5f - 70.f * UI * K, IY = SY + 82.f * UI;
					const FLinearColor G = bActive ? ColGreen : ColText;
					Panel(IX, IY, 140.f * UI * K, 9.f * UI, G);              // 총열
					Panel(IX + 28.f * UI * K, IY + 9.f * UI, 72.f * UI * K, 14.f * UI, G); // 몸통
					Panel(IX + 100.f * UI * K, IY + 4.f * UI, 40.f * UI * K, 17.f * UI, G); // 개머리판
					Panel(IX + 54.f * UI * K, IY + 23.f * UI, 11.f * UI, 22.f * UI, G); // 손잡이
					if (WT != 2) Panel(IX + 40.f * UI * K, IY - 8.f * UI, 34.f * UI * K, 8.f * UI, G);  // 스코프
					Text(Names[i], SX + SW * 0.5f, SY + 128.f * UI, ColText, 0.8f, 1);
					Text(Sides[i] + TEXT("  -  ") + Detail(i), SX + SW * 0.5f, SY + 172.f * UI, ColDim, 0.55f, 1);
					if (bActive)
						Text(TEXT("EQUIPPED"), SX + SW - 36.f * UI, SY + 18.f * UI, ColGreen, 0.6f, 2);
					if (bHov)
						Text(TEXT("우클릭 : 버리기"), SX + SW * 0.5f, SY + SH - 30.f * UI, ColAccent, 0.8f, 1);
				}
				else
					Text(TEXT("EMPTY"), SX + SW * 0.5f, SY + 100.f * UI, ColDim, 1.1f, 1);
			}
			P->SetInvHover(Hover);
			Text(FString::Printf(TEXT("%s : 줍기      휠 : 무기 교체      %s : 닫기"), *FTrainingInput::KeyLabel(ETrainingAction::Pickup), *FTrainingInput::KeyLabel(ETrainingAction::Inventory)), CXm, SY + SH + 36.f * UI, ColDim, 0.8f, 1);
		}
		else if (const AActor* NP = P->NearestPickup())
		{
			int32 Type = 0;
			for (const FName& Tg : NP->Tags)
				if (Tg.ToString().StartsWith(TEXT("WT"))) Type = FCString::Atoi(*Tg.ToString().Mid(2));
			Text(FString::Printf(TEXT("%s : %s 줍기"), *FTrainingInput::KeyLabel(ETrainingAction::Pickup), ATPSPlayer::StatsOf(Type).Full), W * 0.5f, H * 0.62f, ColGold, 0.9f, 1);
		}
	}

	// ================= 무기 해제 안내 =================
	if (const ATPSPlayer* P = Cast<ATPSPlayer>(GetOwningPawn()))
	{
		if (P->IsHolstered())
			Text(FString::Printf(TEXT("무기 해제됨  -  %s : 장착   %s : 왼쪽   %s : 오른쪽"), *FTrainingInput::KeyLabel(ETrainingAction::Holster), *FTrainingInput::KeyLabel(ETrainingAction::Slot1), *FTrainingInput::KeyLabel(ETrainingAction::Slot2)), W * 0.5f, H * 0.78f, ColGold, 0.9f, 1);
	}

	// ================= 로비: 무기 2개 선택 → 교전 맵 / 훈련장 =================
	if (M->bLobby)
	{
		ATrainingRangeManager* MM = const_cast<ATrainingRangeManager*>(M);
		float MX = -1.f, MY = -1.f;
		if (APlayerController* PCl = GetOwningPlayerController()) PCl->GetMousePosition(MX, MY);
		Panel(0.f, 0.f, W, H, FLinearColor(0.f, 0.f, 0.f, 0.95f));
		Text(TEXT("LOADOUT"), CXm, H * 0.07f, ColText, 2.6f, 1);
		Panel(CXm - 60.f * UI, H * 0.07f + 104.f * UI, 120.f * UI, 3.f * UI, ColAccent);
		Text(TEXT("무기 2개를 고르세요  (먼저 고른 무기 = 1번 슬롯)"), CXm, H * 0.07f + 120.f * UI, ColDim, 0.75f, 1);

		const float CW = 290.f * UI, CH = 250.f * UI, CG = 30.f * UI;
		const float CY = H * 0.30f, CX0 = CXm - (CW * 3.f + CG * 2.f) * 0.5f;
		int32 Hover = -1;
		for (int32 t = 0; t < 3; ++t)
		{
			const ATPSPlayer::FGunStats& G = ATPSPlayer::StatsOf(t);
			const float X = CX0 + t * (CW + CG);
			const bool bHov = MX >= X && MX <= X + CW && MY >= CY && MY <= CY + CH;
			if (bHov) Hover = t;
			const int32 Order = M->LobbyPick.IndexOfByKey(t);
			const bool bSel = Order != INDEX_NONE;
			Para(X, CY, CW, CH, 22.f * UI, bSel ? Srgb(34, 30, 14, 0.96f) : (bHov ? Srgb(38, 24, 32, 0.96f) : ColNavy));
			ParaOutline(X, CY, CW, CH, 22.f * UI, bSel ? ColGold : (bHov ? ColAccent : ColDim.CopyWithNewOpacity(0.6f)), bSel ? 3.f : 2.f);
			// 총 모양 아이콘
			const float K = t == 0 ? 1.f : (t == 1 ? 0.86f : 0.72f);
			const float IX = X + CW * 0.5f - 70.f * UI * K, IY = CY + 50.f * UI;
			const FLinearColor IC = bSel ? ColGold : ColText;
			Panel(IX, IY, 140.f * UI * K, 9.f * UI, IC);
			Panel(IX + 28.f * UI * K, IY + 9.f * UI, 72.f * UI * K, 14.f * UI, IC);
			Panel(IX + 100.f * UI * K, IY + 4.f * UI, 40.f * UI * K, 17.f * UI, IC);
			Panel(IX + 54.f * UI * K, IY + 23.f * UI, 11.f * UI, 22.f * UI, IC);
			if (t != 2) Panel(IX + 40.f * UI * K, IY - 8.f * UI, 34.f * UI * K, 8.f * UI, IC);
			Text(G.Full, X + CW * 0.5f, CY + 108.f * UI, ColText, 0.85f, 1);
			Text(FString::Printf(TEXT("%s  /  %d발  /  데미지 %d"), G.Name, G.Mag, FMath::RoundToInt(G.Damage)), X + CW * 0.5f, CY + 146.f * UI, ColDim, 0.6f, 1);
			Text(G.bAuto ? TEXT("연발 / 단발 전환") : (G.Bolt > 0.f ? TEXT("볼트액션 · 저격 스코프") : TEXT("반자동 · 중배율 스코프")), X + CW * 0.5f, CY + 176.f * UI, ColDim, 0.6f, 1);
			Text(G.bAuto ? TEXT("근접~중거리 / 반동 작음") : (G.Bolt > 0.f ? TEXT("원거리 / 한 발의 무게") : TEXT("중거리 / 정확한 템포")), X + CW * 0.5f, CY + 204.f * UI, ColDim, 0.55f, 1);
			if (bSel)
				Text(FString::Printf(TEXT("SLOT %d"), Order + 1), X + CW - 30.f * UI, CY + 12.f * UI, ColGold, 0.8f, 2);
		}
		// 버튼
		const bool bReady = M->LobbyPick.Num() == 2;
		const float BW = 300.f * UI, BH = 62.f * UI, BG = 40.f * UI, BY = CY + CH + 56.f * UI;
		const TCHAR* BL[2] = { TEXT("교전 맵"), TEXT("훈련장") };
		const TCHAR* BS[2] = { TEXT("봇과 실전 / 엄폐물 전장"), TEXT("표적 사격 훈련") };
		for (int32 b = 0; b < 2; ++b)
		{
			const float X = CXm - BW - BG * 0.5f + b * (BW + BG);
			const bool bHov = bReady && MX >= X && MX <= X + BW && MY >= BY && MY <= BY + BH;
			if (bHov) Hover = 3 + b;
			const FLinearColor Edge = !bReady ? ColDim.CopyWithNewOpacity(0.4f) : (bHov ? ColText : (b == 0 ? ColAccent : ColGreen));
			Para(X, BY, BW, BH, 16.f * UI, bHov ? Srgb(44, 30, 38, 0.98f) : ColNavy);
			ParaOutline(X, BY, BW, BH, 16.f * UI, Edge, bHov ? 3.f : 2.f);
			Text(BL[b], X + BW * 0.5f, BY + 6.f * UI, bReady ? ColText : ColDim, 1.1f, 1);
			Text(BS[b], X + BW * 0.5f, BY + 40.f * UI, ColDim, 0.5f, 1);
		}
		MM->LobbyHover = Hover;
		Text(bReady ? TEXT("카드를 클릭해 무기를 바꿀 수 있어요   /   로비로 다시 오기 : L") : TEXT("무기를 2개 선택하세요"), CXm, BY + BH + 26.f * UI, ColDim, 0.6f, 1);
	}
}
