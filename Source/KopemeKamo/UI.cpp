#include "Kop.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformApplicationMisc.h"
#include "IPAddress.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SocketSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

// ------------------------------------------------------------------ HUD

AKopHUD* AKopHUD::Get(const UObject* C)
{
	APlayerController* PC = C && C->GetWorld() ? C->GetWorld()->GetFirstPlayerController() : nullptr;
	return PC && PC->IsLocalController() ? Cast<AKopHUD>(PC->GetHUD()) : nullptr;
}

void AKopHUD::Toast(const FString& M, uint8 Tone)
{
	if (M.IsEmpty() || (Toasts.Num() && Toasts.Last().Msg == M && Toasts.Last().T < 3)) return;
	Toasts.Add({ M, Tone, 0 });
	if (Toasts.Num() > 5) Toasts.RemoveAt(0);
}

// Canvas kresli text jen s UFont, samotny Slate font by tise nevykreslil nic
static FSlateFontInfo HudFont(float Size, bool bBold)
{
	static TWeakObjectPtr<UFont> Rob;
	if (!Rob.IsValid()) Rob = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	return FSlateFontInfo(Rob.Get(), FMath::Max(6, FMath::RoundToInt(Size)), bBold ? FName("Bold") : FName("Regular"));
}

FVector2D AKopHUD::Text(const FString& S, float X, float Y, int32 Size, FLinearColor Col, float Align, bool bBold)
{
	const FSlateFontInfo F = HudFont(Size * U * .75f, bBold);
	const FVector2D Sz(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, F));
	FCanvasTextItem T(FVector2D(X - Sz.X * Align, Y), FText::FromString(S), F, Col);
	T.EnableShadow(FLinearColor(0, 0, 0, .8f * Col.A), FVector2D(1.5f, 1.5f));
	T.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(T);
	return Sz;
}

void AKopHUD::Panel(float X, float Y, float W, float H, FLinearColor Col)
{
	FCanvasTileItem T(FVector2D(X, Y), FVector2D(W, H), Col);
	T.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(T);
}

// Ikona = skutecny 3D model veci promitnuty do platna. Klic: 0-2 nastroje, 10+ veci, 100+ kousky rudy
void AKopHUD::Icon(int32 Key, float X, float Y, float Size, float Bright)
{
	FIcon* I = Icons.Find(Key);
	if (!I)
	{
		I = &Icons.Add(Key);
		FKit K;
		FRotator R(0, 38, 0);
		if (Key < 10) { Kop::PickModel(K, Key); R = FRotator(0, 90, 0); }
		else if (Key >= 100) AItem::Model(K, uint8(Key - 100));
		else if (Key == 10 + int32(EKind::Tnt)) { for (int32 i = 0; i < 3; ++i) K.Paint(Kop::Red).Cyl(FVector(i == 1 ? 6 : 0, (i - 1) * 11, -16), 6, 6, 34, 10); K.Paint(Kop::Dark).Box(FVector(1, 0, 0), FVector(20, 35, 6), 1).Paint(Kop::Cream).Cyl(FVector(6, 0, 18), 1.2f, 1.2f, 13, 6, true, FVector(0, .4f, 1)).Paint(Kop::Warm, 0, 1).Ball(FVector(6, 5, 31), FVector(4), 8); }
		else AMachine::Full(K, EKind(Key - 10), 200);
		const FQuat Q = FRotator(-24, 0, Key < 10 ? 38 : 0).Quaternion() * R.Quaternion();
		struct FT { FVector A[3]; FLinearColor C; double D; };
		TArray<FT> L;
		FBox B(ForceInit);
		const FVector Lt = FVector(-.55, .45, .75).GetSafeNormal();
		for (int32 i = 0; i + 2 < K.T.Num(); i += 3)
		{
			FT T;
			for (int32 j = 0; j < 3; ++j) { T.A[j] = Q.RotateVector(K.V[K.T[i + j]]); B += T.A[j]; }
			const FVector N = Q.RotateVector((K.N[K.T[i]] + K.N[K.T[i + 1]] + K.N[K.T[i + 2]]).GetSafeNormal());
			if (N.X > .02) continue; // divam se ve smeru +X
			const FColor V = K.C[K.T[i]];
			const float Sh = .42f + .95f * FMath::Max(0.f, float(FVector::DotProduct(N, Lt))) + V.A / 255.f;
			T.C = FLinearColor(V.R / 255.f * Sh + .012f, V.G / 255.f * Sh + .012f, V.B / 255.f * Sh + .012f);
			T.D = (T.A[0].X + T.A[1].X + T.A[2].X) / 3;
			L.Add(T);
		}
		L.Sort([](const FT& P, const FT& Q2) { return P.D > Q2.D; });
		const FVector C0 = B.GetCenter(), E = B.GetExtent();
		const double M = FMath::Max3(E.Y, E.Z, 1.);
		for (const FT& T : L) { for (int32 j = 0; j < 3; ++j) I->P.Add(FVector2D((T.A[j].Y - C0.Y) / M, -(T.A[j].Z - C0.Z) / M)); I->C.Add(T.C); }
	}
	TArray<FCanvasUVTri> Tr;
	Tr.Reserve(I->C.Num());
	const FVector2D O(X, Y);
	for (int32 i = 0; i < I->C.Num(); ++i)
	{
		FCanvasUVTri T;
		T.V0_Pos = O + I->P[i * 3] * Size / 2; T.V1_Pos = O + I->P[i * 3 + 1] * Size / 2; T.V2_Pos = O + I->P[i * 3 + 2] * Size / 2;
		FLinearColor C = I->C[i] * Bright;
		C.A = 1;
		T.V0_Color = T.V1_Color = T.V2_Color = C;
		Tr.Add(T);
	}
	if (!Tr.Num()) return;
	FCanvasTriangleItem It(Tr, GWhiteTexture);
	It.BlendMode = SE_BLEND_Opaque;
	Canvas->DrawItem(It);
}

bool AKopHUD::Project3(FVector P, FVector2D& O) const
{
	const FVector S = Canvas->Project(P);
	O = FVector2D(S.X, S.Y);
	return S.Z > 0;
}

FString AKopHUD::Goal(const AKopState* G) const
{
	int32 Belts = 0, Drills = 0, Furn = 0;
	for (TActorIterator<AMachine> It(GetWorld()); It; ++It) { Belts += It->Kind == EKind::Belt; Drills += It->Kind == EKind::Drill; Furn += It->Kind == EKind::Furnace; }
	if (G->bWon) return TEXT("Máte hotovo! Můžete dál vylepšovat továrnu.");
	if (G->Earned == 0) return TEXT("Sjeďte výtahem dolů, nakopejte rudu a pošlete ji násypkou nahoru.");
	if (G->Lvl(ELvl::Pick) == 0) return TEXT("Vydělejte 30 Kč a kupte u strejdy Franty krumpáč.");
	if (Belts < 6) return TEXT("Postavte pás od skluzu k výkupně, ať se ruda prodává sama.");
	if (Drills == 0) return TEXT("Kupte vrták a dejte ho na bohatou žílu (hledejte klávesou Q).");
	if (!G->bFloor2) return TEXT("Na patře 1 je vzadu propadlá chodba. Prokopejte se jí dolů!");
	if (Furn == 0) return TEXT("Postavte pec. Ingoty mají mnohem vyšší cenu, topí se uhlím.");
	return FString::Printf(TEXT("Vydělejte 3000 Kč na šachtu k patru 3 (%d / 3000)."), G->Money);
}

void AKopHUD::DrawHUD()
{
	Super::DrawHUD();
	AKopPC* PC = Cast<AKopPC>(GetOwningPlayerController());
	AKopChar* C = PC ? PC->Ch() : nullptr;
	const AKopState* G = AKopState::Get(this);
	const AWorldGen* W = AWorldGen::Get(this);
	if (!Canvas || !PC || PC->MenuKind == 3) return;
	const float SX = Canvas->SizeX, SY = Canvas->SizeY, Dt = GetWorld()->GetDeltaSeconds(), Now = GetWorld()->GetTimeSeconds();
	U = SY / 1080.f;
	const FLinearColor White(.95f, .92f, .85f), Gold(1, .74f, .18f), Dim(.75f, .72f, .66f), Bg(.02f, .016f, .012f, .62f), Red(1, .25f, .15f), Green(.45f, 1, .45f);
	if (!C || !G || !W || !W->bReady)
	{
		Panel(0, 0, SX, SY, FLinearColor(.015f, .012f, .01f, 1));
		Text(TEXT("Fárám do dolu…"), SX / 2, SY / 2 - 20 * U, 40, Gold, .5f);
		return;
	}
	FVector VL; FRotator VR;
	PC->GetPlayerViewPoint(VL, VR);

	// cmuchadlo: znacky rud skrz skalu
	const float Sc = Now - C->ScanT;
	if (Sc < 5)
	{
		const float Range = 900 + 550 * G->Lvl(ELvl::Scan), Wave = Sc * 1500, A = FMath::Clamp(5 - Sc, 0.f, 1.f);
		for (int32 i = 0; i < W->Nodes.Num(); ++i)
		{
			const FNode& N = W->Nodes[i];
			const float D = FVector::Dist(N.Pos, C->GetActorLocation());
			if (!W->Alive(i) || D > (N.bVein ? Range * 1.5f : Range) || D > Wave) continue;
			FVector2D P;
			if (!Project3(N.Pos, P)) continue;
			static const TCHAR* Nm[3] = { TEXT("uhlí"), TEXT("měď"), TEXT("železo") };
			const FLinearColor Cl = N.Ore == EOre::Coal ? FLinearColor(.72f, .72f, .78f, A) : (N.Ore == EOre::Copper ? FLinearColor(1, .5f, .2f, A) : FLinearColor(.55f, .78f, 1, A));
			const float R = (N.bVein ? 9 : (N.bBig ? 7 : 4)) * U;
			Panel(P.X - R - 1.5f * U, P.Y - R - 1.5f * U, 2 * R + 3 * U, 2 * R + 3 * U, FLinearColor(0, 0, 0, .6f * A));
			Panel(P.X - R, P.Y - R, 2 * R, 2 * R, Cl);
			if (N.bVein || N.bBig) Text(FString::Printf(TEXT("%s %s · %d m"), N.bVein ? TEXT("ŽÍLA") : TEXT("VELKÝ KUS"), Nm[int32(N.Ore)], int32(D / 100)), P.X, P.Y + 12 * U, 17, Cl, .5f);
		}
	}
	// kamos: jmeno, bublina, sipka
	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
	{
		FVector2D P;
		if (*It != C && Project3(It->GetActorLocation() + FVector(0, 0, 118), P))
		{
			const APlayerState* PS = It->GetPlayerState();
			const int32 M = int32(FVector::Dist(It->GetActorLocation(), VL) / 100);
			Text(FString::Printf(TEXT("%s%s"), PS ? *PS->GetPlayerName() : TEXT("Kámoš"), M > 6 ? *FString::Printf(TEXT(" · %d m"), M) : TEXT("")), P.X, P.Y, 20, FLinearColor(.6f, .9f, 1), .5f);
		}
		if (Now - It->BubbleT < 3.2f)
		{
			if (*It == C) P = FVector2D(SX / 2, SY * .70f);
			else if (!Project3(It->GetActorLocation() + FVector(0, 0, 150), P)) continue;
			const float Wd = It->Bubble.Len() * 13.5f * U + 24 * U;
			Panel(P.X - Wd / 2, P.Y - 40 * U, Wd, 36 * U, FLinearColor(.95f, .92f, .85f, .92f));
			const FSlateFontInfo F = HudFont(17 * U, true);
			const FVector2D Sz(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(It->Bubble, F));
			FCanvasTextItem T(FVector2D(P.X - Sz.X / 2, P.Y - 22 * U - Sz.Y / 2), FText::FromString(It->Bubble), F, FLinearColor(.05f, .035f, .02f));
			Canvas->DrawItem(T);
		}
	}
	// popisky stroju
	for (TActorIterator<AMachine> It(GetWorld()); It; ++It)
	{
		const bool bBad = It->Kind == EKind::Drill && It->Rubble;
		const float D = FVector::Dist(It->GetActorLocation(), VL);
		if (It->Kind == EKind::Belt || It->Kind == EKind::Lamp || It->Kind == EKind::LiftCall || (!bBad && D > 520) || (bBad && Kop::FloorOf(VL.Z) != 2)) continue;
		FVector2D P;
		const float H = It->Kind == EKind::Shop ? 285 : (It->Kind == EKind::Support ? 190 : (It->Kind == EKind::Drill ? 60 : (It->Kind == EKind::Hopper ? 135 : 250)));
		if (Project3(It->GetActorLocation() + FVector(0, 0, H), P)) Text(It->Label(), P.X, P.Y, 19, bBad ? Red : White, .5f);
	}
	for (int32 i = Pops.Num() - 1; i >= 0; --i)
	{
		FPop& Q = Pops[i];
		Q.T += Dt;
		if (Q.T > 1.3f) { Pops.RemoveAt(i); continue; }
		FVector2D P;
		if (FVector::Dist(Q.Loc, VL) < 2500 && Project3(Q.Loc + FVector(0, 0, Q.T * 70), P)) Text(Q.Msg, P.X, P.Y, 27, FLinearColor(Q.Col.R, Q.Col.G, Q.Col.B, FMath::Min(1.f, (1.3f - Q.T) * 2)), .5f);
	}

	// zamerovac
	const float X0 = SX / 2, Y0 = SY / 2;
	Panel(X0 - 2 * U, Y0 - 2 * U, 4 * U, 4 * U, FLinearColor(1, 1, 1, .85f));
	if (!C->Hint.IsEmpty()) Text(C->Hint, X0, Y0 + 46 * U, 22, White, .5f);
	else if (C->Held > 0 && !C->Spot.bOk && !C->Spot.Why.IsEmpty()) Text(C->Spot.Why, X0, Y0 + 46 * U, 19, FLinearColor(1, .6f, .4f), .5f);
	if (C->Held >= 1 && C->Held <= 3) Text(TEXT("R  otočit"), X0, Y0 + 76 * U, 18, Dim, .5f);

	// vlevo nahore: penize a ukol
	Panel(24 * U, 24 * U, 250 * U, 62 * U, Bg);
	Panel(24 * U, 24 * U, 5 * U, 62 * U, Gold);
	Text(FString::Printf(TEXT("%d Kč"), G->Money), 44 * U, 34 * U, 34, Gold);
	const FString Gl = Goal(G);
	Text(TEXT("ÚKOL"), 26 * U, 98 * U, 15, Gold);
	Text(Gl, 26 * U, 116 * U, 19, White, 0, false);

	// dokud jsem sam, pripominam kod pro kamose
	if (PC->HasAuthority() && G->PlayerArray.Num() < 2)
	{
		const UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
		static FString Code;
		static double Next = 0;
		if (FPlatformTime::Seconds() > Next) { Code = GI && !GI->bLan ? GI->MyCode() : FString(); Next = FPlatformTime::Seconds() + (Code.IsEmpty() ? 30 : 2); }
		Text(Code.IsEmpty() ? FString(TEXT("Adresu pro kámoše najdeš pod Esc")) : TEXT("Kód pro kámoše:  ") + Code, SX - 26 * U, 98 * U, 19, Gold, 1);
	}

	// vpravo nahore: patro
	const int32 Fl = Kop::FloorOf(C->GetActorLocation().Z);
	Panel(SX - 214 * U, 24 * U, 190 * U, 62 * U, Bg);
	Text(Fl == 0 ? FString(TEXT("Dvorek")) : FString::Printf(TEXT("Patro %d"), Fl), SX - 38 * U, 32 * U, 25, White, 1);
	Text(FString::Printf(TEXT("hloubka %d m"), FMath::Max(0, int32((82 - C->GetActorLocation().Z) / 100))), SX - 38 * U, 61 * U, 16, Dim, 1, false);

	// krosna
	const int32 Cap = Kop::BagCap(G->Lvl(ELvl::Bag));
	const float Bs = 30 * U, Bx = SX - 38 * U - Cap * (Bs + 4 * U);
	Text(C->Bag.Num() >= Cap ? TEXT("KROSNA PLNÁ") : TEXT("KROSNA"), SX - 38 * U, SY - 92 * U, 16, C->Bag.Num() >= Cap ? Red : Dim, 1);
	for (int32 i = 0; i < Cap; ++i)
	{
		const FLinearColor Cl = C->Bag.IsValidIndex(i) ? FLinearColor(.16f, .11f, .065f, .9f) : FLinearColor(.02f, .016f, .012f, .6f);
		Panel(Bx + i * (Bs + 4 * U) - U, SY - 66 * U - U, Bs + 2 * U, Bs + 2 * U, FLinearColor(1, .9f, .7f, .25f));
		Panel(Bx + i * (Bs + 4 * U), SY - 66 * U, Bs, Bs, Cl);
		if (C->Bag.IsValidIndex(i)) Icon(100 + C->Bag[i], Bx + i * (Bs + 4 * U) + Bs / 2, SY - 66 * U + Bs / 2, Bs * .86f, 1.5f);
	}
	// zivoty
	Text(TEXT("KOSTI V CELKU"), 38 * U, SY - 92 * U, 16, Dim);
	Panel(38 * U, SY - 64 * U, 230 * U, 15 * U, Bg);
	Panel(38 * U, SY - 64 * U, 230 * U * FMath::Clamp(C->Hp / 100, 0.f, 1.f), 15 * U, C->Hp > 35 ? FLinearColor(.45f, .05f, .025f, .95f) : FLinearColor(1, .1f, .05f, .6f + .4f * FMath::Sin(Now * 9)));

	// lista veci
	const float Cw = 106 * U, Ch = 92 * U, Cx0 = X0 - Cw * 4, Cy = SY - 116 * U;
	{
		const int32 N = C->Held ? G->Items[C->Held - 1] : 1;
		const FString Nm = C->Held ? FString::Printf(TEXT("%s · %s"), Kop::HeldName(C->Held), N ? *FString::Printf(TEXT("máš %d"), N) : TEXT("došlo, kup u Franty")) : FString(Kop::PickName(G->Lvl(ELvl::Pick)));
		Text(TEXT("V ruce: ") + Nm, X0, Cy - 46 * U, 22, N ? Gold : Red, .5f);
	}
	for (int32 i = 0; i <= NumItems; ++i)
	{
		const bool bSel = C->Held == i;
		const float X = Cx0 + i * Cw;
		const int32 Cnt = i ? G->Items[i - 1] : 1;
		const float Up = bSel ? 10 * U : 0;
		if (bSel) Panel(X, Cy - Up - 3 * U, Cw, Ch + 6 * U, Gold); // zlaty ramecek = tohle drzis
		Panel(X + 3 * U, Cy - Up, Cw - 6 * U, Ch, bSel ? FLinearColor(.10f, .055f, .018f, 1) : Bg);
		Icon(i ? 9 + i : G->Lvl(ELvl::Pick), X + Cw / 2, Cy - Up + 50 * U, (bSel ? 78 : 68) * U, Cnt ? 1.35f : .22f);
		Text(FString::FromInt(i + 1), X + 10 * U, Cy - Up + 3 * U, 14, Dim);
		if (i) Text(FString::Printf(TEXT("%d×"), Cnt), X + Cw - 9 * U, Cy - Up + 3 * U, 16, Cnt ? Gold : FLinearColor(.5f, .48f, .45f), 1);
	}

	// hlasky
	float Ty = 150 * U;
	for (int32 i = Toasts.Num() - 1; i >= 0; --i)
	{
		FToast& T = Toasts[i];
		T.T += Dt;
		const float Life = T.Tone == 3 ? 9 : 5;
		if (T.T > Life) { Toasts.RemoveAt(i); continue; }
		const float A = FMath::Min(1.f, FMath::Min(T.T * 5, (Life - T.T) * 2));
		FLinearColor Cl = T.Tone == 1 ? Green : (T.Tone == 2 ? FLinearColor(1, .55f, .3f) : (T.Tone == 3 ? Gold : White));
		Cl.A = A;
		const FVector2D Sz = Text(T.Msg, X0, Ty, T.Tone == 3 ? 32 : 24, Cl, .5f);
		Ty += Sz.Y + 8 * U;
	}
	if (!G->Alarm.IsEmpty())
	{
		const float B = .55f + .45f * FMath::Sin(Now * 7);
		Panel(X0 - 390 * U, 30 * U, 780 * U, 52 * U, FLinearColor(.45f, .02f, .01f, .45f + .35f * B));
		Text(G->Alarm, X0, 40 * U, 28, FLinearColor(1, .85f, .7f), .5f);
	}
}

// ------------------------------------------------------------------ styl menu

namespace
{
	const FLinearColor CBg(.035f, .025f, .018f, .96f), CGold(1, .62f, .12f), CWhite(.93f, .89f, .80f), CDim(.62f, .56f, .48f);

	const FButtonStyle& Btn(bool bMain)
	{
		auto Mk = [](FLinearColor C) { return FButtonStyle()
			.SetNormal(FSlateRoundedBoxBrush(C, 8.f)).SetHovered(FSlateRoundedBoxBrush(C * 1.45f, 8.f)).SetPressed(FSlateRoundedBoxBrush(C * .8f, 8.f))
			.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(.05f, .045f, .04f, .8f), 8.f)).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0, 2, 0, 0)); };
		static const FButtonStyle A = Mk(FLinearColor(.62f, .24f, .025f)), B = Mk(FLinearColor(.12f, .085f, .055f));
		return bMain ? A : B;
	}
	const FSlateBrush* Card() { static const FSlateRoundedBoxBrush B(CBg, 14.f, FLinearColor(.35f, .19f, .06f), 2.f); return &B; }
	const FSlateBrush* Row() { static const FSlateRoundedBoxBrush B(FLinearColor(.075f, .055f, .038f), 8.f); return &B; }

	TSharedRef<STextBlock> Txt(const FString& S, int32 Size, FLinearColor C, bool bBold = true)
	{
		return SNew(STextBlock).Text(FText::FromString(S)).Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size)).ColorAndOpacity(C).AutoWrapText(true);
	}
	TSharedRef<SWidget> Button(const FString& S, TFunction<void()> Fn, bool bMain = false, int32 Size = 16)
	{
		return SNew(SButton).ButtonStyle(&Btn(bMain)).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(18, 11))
			.OnClicked_Lambda([Fn] { Fn(); return FReply::Handled(); })[SNew(STextBlock).Text(FText::FromString(S)).Font(FCoreStyle::GetDefaultFontStyle("Bold", Size)).ColorAndOpacity(CWhite)];
	}
	FString MyIPs()
	{
		FString Out;
		TArray<TSharedPtr<FInternetAddr>> L;
		if (ISocketSubsystem* S = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) S->GetLocalAdapterAddresses(L);
		for (const TSharedPtr<FInternetAddr>& A : L)
		{
			const FString I = A->ToString(false);
			if (I.Contains(TEXT(":")) || I.StartsWith(TEXT("127.")) || I.StartsWith(TEXT("169.254"))) continue;
			int32 B = 0; { TArray<FString> P; I.ParseIntoArray(P, TEXT(".")); if (P.Num() == 4) B = FCString::Atoi(*P[1]); }
			const TCHAR* Kd = I.StartsWith(TEXT("26.")) ? TEXT("přes internet, Radmin VPN") : (I.StartsWith(TEXT("100.")) && B >= 64 && B < 128 ? TEXT("přes internet, Tailscale") : TEXT("jen na stejné Wi-Fi"));
			Out += FString(Out.IsEmpty() ? TEXT("") : TEXT("\n")) + I + TEXT("   (") + Kd + TEXT(")");
		}
		return Out.IsEmpty() ? FString(TEXT("nenašel jsem žádnou")) : Out;
	}
	FSlateFontInfo EditFont() { return FCoreStyle::GetDefaultFontStyle("Regular", 16); }
}

TSharedRef<SWidget> AKopPC::MainMenu()
{
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	TWeakObjectPtr<UKopGameInstance> W = GI;
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()[Txt(TEXT("KOPEME, KÁMO!"), 44, CGold)];
	V->AddSlot().AutoHeight().Padding(2, 0, 0, 20)[Txt(TEXT("Dva kopáči, jedna lžička a strejda Franta."), 14, CDim, false)];
	const bool bSteam = GI->SteamReady();
	if (!GI->NetError.IsEmpty()) V->AddSlot().AutoHeight().Padding(0, 0, 0, 14)[Txt(GI->NetError, 13, FLinearColor(1, .4f, .25f))];
	V->AddSlot().AutoHeight()[Txt(TEXT("Tvoje jméno"), 12, CDim)];
	V->AddSlot().AutoHeight().Padding(0, 4, 0, 18)[SNew(SEditableTextBox).Font(EditFont()).Padding(FMargin(10, 8)).Text(FText::FromString(GI->PlayerName)).OnTextChanged_Lambda([W](const FText& T) { if (W.IsValid()) W->PlayerName = T.ToString(); })];
	if (UKopGameInstance::HasSave())
	{
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Button(TEXT("Hostovat: pokračovat v uložené hře"), [W] { if (W.IsValid()) W->Host(true); }, true)];
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 20)[Button(TEXT("Hostovat: nová hra (starou přepíše)"), [W] { if (W.IsValid()) W->Host(false); })];
	}
	else V->AddSlot().AutoHeight().Padding(0, 0, 0, 20)[Button(TEXT("Hostovat novou hru"), [W] { if (W.IsValid()) W->Host(false); }, true)];
	if (bSteam)
	{
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Txt(TEXT("Tvůj kód pro kámoše (platí pořád)"), 12, CDim)];
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 20)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Txt(GI->MyCode(), 26, CGold)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Zkopírovat"), [W] { if (W.IsValid()) FPlatformApplicationMisc::ClipboardCopy(*W->MyCode()); })]
		];
	}
	else V->AddSlot().AutoHeight().Padding(0, 0, 0, 20)[Txt(TEXT("Steam neběží. Zapni ho, přihlas se a spusť hru znovu – pak dostaneš kód, přes který se kámoš připojí odkudkoli. Bez Steamu to jde jen na stejné Wi-Fi."), 13, FLinearColor(1, .6f, .3f))];
	V->AddSlot().AutoHeight()[Txt(TEXT("Kód od kámoše, který hostuje"), 12, CDim)];
	V->AddSlot().AutoHeight().Padding(0, 4, 0, 20)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 8, 0)[SNew(SEditableTextBox).Font(EditFont()).Padding(FMargin(10, 8)).HintText(FText::FromString(TEXT("např. ABCD-EFG"))).Text(FText::FromString(GI->LastIP)).OnTextChanged_Lambda([W](const FText& T) { if (W.IsValid()) W->LastIP = T.ToString(); })]
		+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Připojit"), [W] { if (W.IsValid() && !W->LastIP.TrimStartAndEnd().IsEmpty()) W->Join(W->LastIP); }, true)]
	];
	if (bSteam)
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 14)
		[
			SNew(SButton).ButtonStyle(&Btn(false)).HAlign(HAlign_Center).ContentPadding(FMargin(12, 7)).OnClicked_Lambda([W] { if (W.IsValid()) W->bLan = !W->bLan; return FReply::Handled(); })
			[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12)).ColorAndOpacity(CDim).Text_Lambda([W] { return FText::FromString(W.IsValid() && W->bLan ? TEXT("Hostuju: jen na stejné Wi-Fi, přes IP adresu (změnit)") : TEXT("Hostuju: odkudkoli, přes kód (změnit)")); })]
		];
	V->AddSlot().AutoHeight()[Button(TEXT("Konec"), [this] { UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); })];
	return SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90, 0, 0, 0)[SNew(SBox).WidthOverride(520)[SNew(SBorder).BorderImage(Card()).Padding(FMargin(32, 26))[V]]];
}

TSharedRef<SWidget> AKopPC::ShopMenu()
{
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1)[Txt(TEXT("Krám strejdy Franty"), 26, CGold)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 24)).ColorAndOpacity(CWhite).Text_Lambda([this] { const AKopState* G = AKopState::Get(this); return FText::FromString(FString::Printf(TEXT("%d Kč"), G ? G->Money : 0)); })]
	];
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 12)[Txt(TEXT("„Kvalitní zboží, chlapi. Reklamace neberu.“"), 12, CDim, false)];
	TSharedRef<SHorizontalBox> Cols = SNew(SHorizontalBox);
	TSharedRef<SVerticalBox> L = SNew(SVerticalBox), R = SNew(SVerticalBox);
	Cols->AddSlot().FillWidth(1).Padding(0, 0, 6, 0)[L];
	Cols->AddSlot().FillWidth(1).Padding(6, 0, 0, 0)[R];
	for (int32 i = 0; i < Kop::Shop().Num(); ++i)
	{
		const FShopRow& S = Kop::Shop()[i];
		auto Price = [this, i]() -> int32
		{
			const AKopState* G = AKopState::Get(this);
			const FShopRow& Q = Kop::Shop()[i];
			if (!G || (Q.Item == -2 && G->bWon)) return -1;
			const int32 Lv = Q.Lvl >= 0 ? G->Lvls[Q.Lvl] : 0;
			return Q.Price.IsValidIndex(Lv) ? Q.Price[Lv] : -1;
		};
		((i < 5 || i == 12) ? L : R)->AddSlot().AutoHeight().Padding(0, 0, 0, 7)
		[
			SNew(SBorder).BorderImage(Row()).Padding(FMargin(12, 8))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 14)).ColorAndOpacity(CWhite).Text_Lambda([this, i]
					{
						const FShopRow& Q = Kop::Shop()[i];
						const AKopState* G = AKopState::Get(this);
						FString T = Q.Name;
						if (G && Q.Lvl == int32(ELvl::Pick) && G->Lvls[0] < 2) T = Kop::PickName(G->Lvls[0] + 1);
						else if (G && Q.Item >= 0) T += FString::Printf(TEXT("   máte %d"), G->Items[Q.Item]);
						return FText::FromString(T);
					})]
					+ SVerticalBox::Slot().AutoHeight()[Txt(S.Info, 11, CDim, false)]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)
				[
					SNew(SBox).WidthOverride(112)
					[
						SNew(SButton).ButtonStyle(&Btn(true)).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(6, 8))
						.IsEnabled_Lambda([this, Price] { const AKopState* G = AKopState::Get(this); const int32 P = Price(); return G && P >= 0 && G->Money >= P; })
						.OnClicked_Lambda([this, i] { ServerBuy(i); return FReply::Handled(); })
						[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)).ColorAndOpacity(CWhite).Text_Lambda([Price] { const int32 P = Price(); return FText::FromString(P < 0 ? FString(TEXT("Máte")) : FString::Printf(TEXT("%d Kč"), P)); })]
					]
				]
			]
		];
	}
	V->AddSlot().AutoHeight()[Cols];
	V->AddSlot().AutoHeight().Padding(0, 10, 0, 0)[Button(TEXT("Zavřít  (Esc)"), [this] { CloseMenu(); })];
	return SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(980)[SNew(SBorder).BorderImage(Card()).Padding(FMargin(28, 22))[V]]];
}

TSharedRef<SWidget> AKopPC::PauseMenu()
{
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 14)[Txt(TEXT("Pauza na svačinu"), 28, CGold)];
	if (HasAuthority())
	{
		UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
		const FString Code = GI && !GI->bLan ? GI->MyCode() : FString();
		V->AddSlot().AutoHeight()[Txt(Code.IsEmpty() ? TEXT("Kámoš zadá v menu jednu z těchto adres:") : TEXT("Kámoš zadá v menu tenhle kód:"), 13, CDim, false)];
		V->AddSlot().AutoHeight().Padding(0, 2, 0, 6)[Txt(Code.IsEmpty() ? MyIPs() : Code, Code.IsEmpty() ? 15 : 28, CWhite)];
		if (!Code.IsEmpty()) V->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 14)[Button(TEXT("Zkopírovat kód"), [Code] { FPlatformApplicationMisc::ClipboardCopy(*Code); }, false, 13)];
	}
	V->AddSlot().AutoHeight()[Txt(TEXT("Ovládání"), 14, CGold)];
	V->AddSlot().AutoHeight().Padding(0, 4, 0, 16)[Txt(TEXT("WASD  pohyb        mezerník  skok\nLevé tlačítko  kopat / postavit        Pravé tlačítko  hodit kousek z krosny\nE  použít, chytit, vložit        Q  čmuchadlo (ve výtahu: nahoru)\nKolečko nebo 1–8  výběr věci        R  otočit        X  sbalit stroj\nG  zařvat na kámoše"), 13, CWhite, false)];
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Button(TEXT("Zpátky do práce"), [this] { CloseMenu(); }, true)];
	V->AddSlot().AutoHeight()[Button(HasAuthority() ? TEXT("Uložit a odejít do menu") : TEXT("Odpojit se"), [this] { Leave(); })];
	return SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(700)[SNew(SBorder).BorderImage(Card()).Padding(FMargin(32, 26))[V]]];
}

// ------------------------------------------------------------------ ovladani

AKopPC::AKopPC() { bAutoManageActiveCameraTarget = true; }

void AKopPC::OpenMenu(int32 Kind)
{
	CloseMenu();
	if (!GEngine || !GEngine->GameViewport || !IsLocalController()) return;
	if (AKopChar* C = Ch()) C->bFire = false;
	MenuKind = Kind;
	Menu = Kind == 1 ? ShopMenu() : (Kind == 2 ? PauseMenu() : MainMenu());
	GEngine->GameViewport->AddViewportWidgetContent(Menu.ToSharedRef(), 10);
	bShowMouseCursor = true;
	FInputModeGameAndUI M;
	M.SetWidgetToFocus(Menu);
	M.SetHideCursorDuringCapture(false);
	SetInputMode(M);
}

void AKopPC::CloseMenu()
{
	if (Menu.IsValid() && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
	Menu.Reset();
	MenuKind = 0;
	if (!IsLocalController()) return;
	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());
}

void AKopPC::Leave()
{
	if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
	CloseMenu();
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/Menu"));
}

void AKopPC::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;
	if (GetWorld()->GetMapName().Contains(TEXT("Menu")))
	{
		ACameraActor* A = GetWorld()->SpawnActor<ACameraActor>(FVector(-1050, -330, 330), FRotator(-9, 24, 0));
		A->GetCameraComponent()->SetFieldOfView(80);
		A->GetCameraComponent()->bConstrainAspectRatio = false;
		bAutoManageActiveCameraTarget = false;
		SetViewTarget(A);
		OpenMenu(3);
	}
	else CloseMenu();
}

void AKopPC::EndPlay(const EEndPlayReason::Type R)
{
	if (Menu.IsValid() && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
	Menu.Reset();
	if (IsLocalController() && HasAuthority()) if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
	Super::EndPlay(R);
}

void AKopPC::KSel(int32 i) { if (AKopChar* C = Ch()) if (!Menu.IsValid()) C->Select(i - C->Held); }

void AKopPC::SetupInputComponent()
{
	Super::SetupInputComponent();
	auto On = [this](FKey K, TFunction<void(AKopChar*)> F, EInputEvent E = IE_Pressed)
	{
		FInputKeyBinding B(FInputChord(K, false, false, false, false), E);
		B.bConsumeInput = false;
		B.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this, F, E] { if (AKopChar* C = Ch()) if (!Menu.IsValid() || E == IE_Released) F(C); });
		InputComponent->KeyBindings.Add(B);
	};
	On(EKeys::LeftMouseButton, [](AKopChar* C) { C->Fire(true); });
	On(EKeys::LeftMouseButton, [](AKopChar* C) { C->Fire(false); }, IE_Released);
	On(EKeys::RightMouseButton, [](AKopChar* C) { C->SwingT = 0; C->ServerThrow(C->GetControlRotation().Vector()); });
	On(EKeys::SpaceBar, [](AKopChar* C) { C->Jump(); });
	On(EKeys::SpaceBar, [](AKopChar* C) { C->StopJumping(); }, IE_Released);
	On(EKeys::E, [](AKopChar* C) { C->Interact(); });
	On(EKeys::Q, [](AKopChar* C) { const ALift* L = ALift::Get(C); if (L && L->Has(C)) C->ServerLift(-1); else C->Scan(); });
	On(EKeys::R, [](AKopChar* C) { C->Rotate(); });
	On(EKeys::G, [](AKopChar* C) { C->ServerShout(); });
	On(EKeys::X, [](AKopChar* C) { if (AMachine* M = Cast<AMachine>(C->Look())) C->ServerRemove(M); });
	On(EKeys::MouseScrollUp, [](AKopChar* C) { C->Select(-1); });
	On(EKeys::MouseScrollDown, [](AKopChar* C) { C->Select(1); });
	const FKey N1[8] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight };
	const FKey N2[8] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight };
	for (int32 i = 0; i < 8; ++i) for (const FKey& K : { N1[i], N2[i] }) On(K, [this, i](AKopChar*) { KSel(i); });
	FInputKeyBinding Esc(FInputChord(EKeys::Escape, false, false, false, false), IE_Pressed);
	Esc.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this] { if (MenuKind == 3) return; if (Menu.IsValid()) CloseMenu(); else OpenMenu(2); });
	InputComponent->KeyBindings.Add(Esc);
}

void AKopPC::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	if (!HasAuthority() && !bAsked)
		if (const AWorldGen* W = AWorldGen::Get(this)) if (W->bGenerated) { bAsked = true; ServerAskWorld(); }
	if (MenuKind == 3)
	{
		if (AActor* V = GetViewTarget()) V->SetActorRotation(FRotator(-9 + FMath::Sin(GetWorld()->GetTimeSeconds() * .13f) * 1.5f, 24 + FMath::Sin(GetWorld()->GetTimeSeconds() * .09f) * 9, 0));
	}
	else if (AKopChar* C = Ch())
	{
		if (!Menu.IsValid())
		{
			float X = 0, Y = 0;
			GetInputMouseDelta(X, Y);
			FRotator R = GetControlRotation();
			R.Yaw += X * 1.6f;
			R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + Y * 1.6f, -88., 88.);
			R.Roll = 0;
			SetControlRotation(R);
			const FRotator Yw(0, R.Yaw, 0);
			const float F = float(IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up)) - float(IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down));
			const float S = float(IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right)) - float(IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Left));
			C->AddMovementInput(FRotationMatrix(Yw).GetUnitAxis(EAxis::X) * F + FRotationMatrix(Yw).GetUnitAxis(EAxis::Y) * S);
		}
	}
	BotTick(Dt);
}

void AKopPC::ServerAskWorld_Implementation() { SnapSent = 0; }

void AKopPC::ClientOps_Implementation(const TArray<FDigOp>& Ops, bool bLast)
{
	if (AWorldGen* W = AWorldGen::Get(this))
	{
		W->ApplyOps(Ops);
		SnapGot += Ops.Num();
		if (bLast) W->bReady = true;
	}
}

void AKopPC::ClientToast_Implementation(const FString& Msg, uint8 Tone)
{
	if (AKopHUD* H = Cast<AKopHUD>(GetHUD())) H->Toast(Msg, Tone);
	if (Tone == 2) Kop::Sfx2D(this, TEXT("S_Nope"), .4f);
}

void AKopPC::ClientOpenShop_Implementation() { OpenMenu(1); }

void AKopPC::ServerBuy_Implementation(int32 Row) { if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Buy(Row, this); }
