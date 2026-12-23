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

// Preview the same stats the server will apply, without duplicating the upgrade formulas.
static FString ShopEffect(const FMountainRun& R, const FMountainRun& Next, int Row, bool CanUpgrade)
{
	if (!CanUpgrade && Row < 4) return TEXT("Nejvyšší stupeň");
	switch (Row)
	{
	case 0: return FString::Printf(TEXT("%lld → %lld za záběr"),R.Power(),R.PowerAt(R.Levels[0]+1));
	case 1: return FString::Printf(TEXT("Kapacita batohu   %d → %d"),R.Capacity(),Next.Capacity());
	case 2: return FString::Printf(TEXT("%.2f → %.2f záběrů za sekundu"),1./R.SwingDelay(),1./Next.SwingDelay());
	case 3: return FString::Printf(TEXT("%.2f → %.2f m/s"),R.WalkSpeed()/100.,Next.WalkSpeed()/100.);
	case 4: return FString::Printf(TEXT("Sám kope   •   síla %lld   •   interval %.2f s"),Next.DrillPower(),Next.DrillDelay());
	default: return FString::Printf(TEXT("Sbírá a prodává   •   kapacita %d   •   %.2f m/s"),Next.CartCapacity(),Next.CartSpeed()/100.);
	}
}

void AKopHUD::DrawHUD()
{
	Super::DrawHUD();
	AKopPC* PC = Cast<AKopPC>(GetOwningPlayerController());
	AKopChar* C = PC ? PC->Ch() : nullptr;
	const AKopState* G = AKopState::Get(this);
	if (!Canvas || !PC || PC->MenuKind || !C || !G || C->ColorIx < 0) return;
	const float W = Canvas->SizeX, H = Canvas->SizeY, Mid = W*.5f;
	U = FMath::Min(H/960.f,W/1350.f);
	const FLinearColor Ink(.008f,.013f,.02f,.86f), Gold(1,.65f,.14f), Mint(.24f,1,.84f), White(.98f,.95f,.89f), Dim(.65f,.7f,.73f);
	const FMountainRun& R = G->Run;
	const FVector P = C->GetActorLocation();
	int64 Load;
	const int Bag = R.Bag(C->ColorIx,&Load);
	const int L = R.Levels[0];
	const TCHAR* Tool = L == 0 ? TEXT("Lžička") : L == 1 ? TEXT("Krumpáč") : L < 18 ? TEXT("Ocelový krumpáč") : L < 48 ? TEXT("Vrták") : TEXT("Diamantový vrták");
	const bool Shop = C->AtCounter() && !PC->bTalents;
	const bool FreeView = !Shop && !PC->bTalents;
	const int Cargo = R.Bag(Mountain::HaulerId);
	const int Loose = R.Bag(-1);
	const bool Full = Loose >= Mountain::GroundLimit || R.Dirt.Num() >= Mountain::MaxLoose;
	const bool CanDig = FreeView && C->CanDig(R);
	const bool OnGold = CanDig && R.HasVein() && C->AimingAtVein(R);
	const bool Intro = !R.Escapes && !R.HasVein() && !R.Outside();
	const FLinearColor Track(.13f,.16f,.19f), Slate(.035f,.055f,.07f,.97f);
	const FMountainSeam* Milestone = nullptr;
	int64 Previous = 0;
	if (FreeView && !R.Outside())
		for (const FMountainSeam& Seam : Mountain::Seams)
		{
			if (R.Dug < Seam.Threshold) { Milestone = &Seam; break; }
			Previous = Seam.Threshold;
		}
	Panel(22*U,22*U,425*U,142*U,Ink);
	Panel(42*U,107*U,385*U,4*U,Track);
	Text(FString::Printf(TEXT("%lld.%09lld %%"),R.Dug/1000000000LL,R.Dug%1000000000LL),42*U,58*U,33,White);
	if (Milestone)
	{
		// During the first trips a single swing barely moves the mountain percentage.
		Text(FString::Printf(TEXT("HORA %d    /    %s"),R.Escapes+1,Milestone->Name),42*U,35*U,18,Gold);
		Text(FString::Printf(TEXT("+%d XP"),Milestone->Bonus),427*U,35*U,18,Mint,1);
		Text(FString::Printf(TEXT("Cíl %lld"),Milestone->Threshold),427*U,71*U,17,Dim,1);
		const float Fill = float(double(R.Dug-Previous)/(Milestone->Threshold-Previous));
		if (Fill>0) Panel(42*U,107*U,385*U*Fill,4*U,Milestone->Tint);
	}
	else
	{
		Text(FString::Printf(TEXT("HORA %d    /    CESTA VEN"),R.Escapes+1),42*U,35*U,18,Gold);
		if (R.Escapes) Text(FString::Printf(TEXT("+%lld %% síly"),25LL*R.Escapes),427*U,35*U,18,Mint,1);
		if (R.Dug) Panel(42*U,107*U,385*U*float(double(R.Dug)/Mountain::Goal),4*U,Gold);
	}
	Text(FString::Printf(TEXT("%s +%d"),Tool,L),42*U,122*U,18,White);
	Text(FString::Printf(TEXT("Síla %lld"),R.Power()),427*U,122*U,18,Gold,1);

	Panel(Mid-210*U,22*U,420*U,(R.HasOrder() ? 142 : 98)*U,Ink);
	Text(FString::Printf(TEXT("ÚROVEŇ %d"),R.Rank),Mid-190*U,35*U,18,Mint);
	Text(FString::Printf(TEXT("%d / %d XP"),R.XP,R.NeedXP()),Mid+190*U,35*U,18,White,1);
	Panel(Mid-190*U,65*U,380*U,5*U,Track);
	if (R.XP && R.NeedXP()>0) Panel(Mid-190*U,65*U,380*U*FMath::Min(1.f,float(R.XP)/R.NeedXP()),5*U,Mint);
	if (R.HasOrder())
	{
		Text(R.OrderName(),Mid-190*U,80*U,19,White);
		Text(FString::Printf(TEXT("%d / %d"),R.OrderProgress,R.OrderGoal()),Mid+190*U,80*U,19,Gold,1);
	}
	if (R.HasOrder() && !FreeView)
	{
		Text(TEXT("Odměna party"),Mid-190*U,119*U,18,Dim);
		Text(FString::Printf(TEXT("+%lld Kč    •    +%d XP"),R.OrderPay(),R.OrderXP()),Mid+190*U,119*U,18,Mint,1);
	}
	else
	{
		const float Y = (R.HasOrder() ? 119 : 80)*U;
		Text(PC->bTalents ? TEXT("[T]  Zavřít") : R.HasOrder() ? TEXT("[T]  Talenty a zakázka") : TEXT("[T]  Talenty"),Mid-190*U,Y,18,Dim);
		Text(FString::Printf(TEXT("Volné body  %d"),R.Points),Mid+190*U,Y,18,R.Points ? Gold : Dim,1);
	}

	Panel(W-447*U,22*U,425*U,142*U,Ink);
	Text(TEXT("POKLADNA"),W-427*U,42*U,18,Dim);
	Text(FString::Printf(TEXT("%lld Kč"),R.Cash),W-42*U,32*U,28,Mint,1);
	Text(FString::Printf(TEXT("Batoh  %d / %d"),Bag,R.Capacity()),W-427*U,78*U,20,Bag>=R.Capacity() ? Gold : White);
	Text(FString::Printf(TEXT("%lld Kč"),Load),W-42*U,78*U,20,White,1);
	const int64 NextPrice = Mountain::Price(0,L);
	if (NextPrice && !R.Outside())
	{
		const float Fill = FMath::Min(1.f, float(R.Cash+Load)/float(NextPrice));
		Text(FString::Printf(TEXT("Další síla   /   %lld Kč"),NextPrice),W-42*U,111*U,18,Fill>=1 ? Mint : Dim,1);
		Panel(W-427*U,144*U,385*U,5*U,Track);
		if (Fill>0) Panel(W-427*U,144*U,385*U*Fill,5*U,Mint);
	}
	else Text(R.Outside() ? TEXT("Průchod otevřen") : TEXT("Maximální síla nástroje"),W-42*U,116*U,19,Gold,1);
	if (FreeView)
	{
		const float CY = H*.5f;
		Panel(Mid-5*U,CY-5*U,10*U,10*U,Ink);
		Panel(Mid-3*U,CY-3*U,6*U,6*U,OnGold ? Gold : CanDig ? Mint : White);
		if (OnGold)
		{
			for (int Side : {-1,1})
			{
				Panel(Mid+(Side*14-4)*U,CY-1.5f*U,8*U,3*U,Gold);
				Panel(Mid-1.5f*U,CY+(Side*14-4)*U,3*U,8*U,Gold);
			}
			Text(TEXT("×3"),Mid,CY+24*U,19,Gold,.5f);
		}
		else if (R.HasVein() && !Full && !R.Outside())
		{
			FVector2D Vein;
			if (PC->ProjectWorldLocationToScreen(R.VeinCenter(),Vein) &&
				Vein.X>36*U && Vein.X<W-36*U && Vein.Y>265*U && Vein.Y<H-190*U)
			{
				// Leave the actual impact point visible.
				for (int Side : {-1,1})
					Panel(Vein.X+(Side*16-1.5f)*U,Vein.Y-7*U,3*U,14*U,Gold);
			}
		}
		if (R.Drill || R.Cart) Panel(22*U,174*U,425*U,(R.Drill && R.Cart ? 84 : 50)*U,Ink);
		if (R.Drill)
		{
			Text(FString::Printf(TEXT("Robotický vrták +%d"),R.Drill),42*U,185*U,19,White);
			Text(R.Outside() ? TEXT("Hotovo") : R.bDrillPaused ? TEXT("[R]  Spustit") :
				!G->bAugerRunning ? TEXT("Čeká na odvoz") : TEXT("[R]  Zastavit"),427*U,185*U,19,R.bDrillPaused ? Gold : Mint,1);
		}
		if (R.Cart)
		{
			const float Y = (R.Drill ? 219 : 185)*U;
			Text(FString::Printf(TEXT("Vozík +%d    •    %d / %d"),R.Cart,Cargo,R.CartCapacity()),42*U,Y,19,White);
			Text(R.bCartParked ? (Cargo ? TEXT("Parkuje po vyložení") : TEXT("[H]  Spustit")) :
				G->bReturning ? TEXT("K výkupu") : Cargo ? TEXT("[F]  Odvézt") : TEXT("[H]  Zaparkovat"),
				427*U,Y,18,R.bCartParked ? Gold : Cargo ? Mint : Dim,1);
		}
	}

	const int Nearby = FreeView ? R.Nearest(P) : INDEX_NONE;
	const FMountainClod* Closest = Nearby>=0 ? &R.Dirt[Nearby] : nullptr;
	if (FreeView && !Closest)
		for (const FMountainClod& D : R.Dirt)
			if (D.Carrier == -1 && (!Closest || FVector::Dist2D(D.Pos,P)<FVector::Dist2D(Closest->Pos,P))) Closest = &D;
	auto Marker = [&](FVector Target, const TCHAR* Name, FLinearColor Col)
	{
		FVector2D Screen;
		if (FreeView && PC->ProjectWorldLocationToScreen(Target,Screen) && Screen.Y > 265*U && Screen.Y < H-210*U &&
			Screen.X>90*U && Screen.X<W-90*U && (FMath::Abs(Screen.X-Mid)>100*U || FMath::Abs(Screen.Y-H*.5f)>60*U))
			Text(Name,Screen.X,Screen.Y,18,Col,.5f);
	};
	if (!Shop) Marker(FVector(Mountain::Counter,0,180),TEXT("VÝKUP  /  DÍLNA"),Mint);
	if (Closest && (Closest->bGold || Intro || !CanDig))
		Marker(Closest->Pos+FVector(0,0,45),Closest->bGold ? TEXT("ZLATO") : TEXT("HLÍNA"),Closest->bGold ? Gold : White);
	FString Hint;
	FLinearColor HintColor = White;
	const float X = Mid-465*U, Top = H*.5f-284*U;
	if (!FreeView) Panel(X,Top,930*U,568*U,FLinearColor(.008f,.013f,.02f,.96f));
	if (PC->bTalents)
	{
		const TCHAR* Names[] = { TEXT("Síla rukou"),TEXT("Rytmus kopání"),TEXT("Větší batoh"),TEXT("Rychlý krok"),TEXT("Motor vrtáku"),TEXT("Korba vozíku") };
		const TCHAR* Effects[] = { TEXT("+10 % k síle nástroje"),TEXT("+5 % k tempu kopání"),TEXT("+2 místa v batohu"),TEXT("+6 % k rychlosti chůze"),TEXT("+12 % k síle robotického vrtáku"),TEXT("+2 místa ve vozíku") };
		Text(FString::Printf(TEXT("TALENTY PARTY    /    Body %d"),R.Points),X+28*U,Top+22*U,24,Mint);
		Text(TEXT("1 bod za stupeň    •    platí i v další hoře"),X+902*U,Top+26*U,19,White,1);
		for (int i=0; i<6; ++i)
		{
			const int Level = R.Talents[i];
			const bool Locked = (i%2) && R.Talents[i-1]<3;
			const FLinearColor Accent = Locked ? Dim : Level>=10 || !R.Points ? Mint : Gold;
			const float Left = X+(28+456*(i%2))*U, Y = Top+(78+143*(i/2))*U;
			if (i%2) Panel(Left-38*U,Y+62*U,38*U,3*U,Locked ? Track : Mint);
			Panel(Left,Y,418*U,126*U,Slate);
			Text(FString::Printf(TEXT("[%d]  %s"),i+1,Names[i]),Left+16*U,Y+12*U,22,Locked ? Dim : White);
			Text(FString::Printf(TEXT("%d / 10"),Level),Left+402*U,Y+14*U,20,Accent,1);
			Text(Effects[i],Left+16*U,Y+45*U,19,Dim);
			for (int j=0; j<10; ++j) Panel(Left+(16+39*j)*U,Y+78*U,35*U,5*U,j<Level ? Mint : Track);
			if (Locked) Text(FString::Printf(TEXT("Vyžaduje [%d] na stupni 3"),i),Left+16*U,Y+92*U,18,Dim);
			else Text(Level>=10 ? TEXT("Maximum") : R.Points ? TEXT("Vylepšit za 1 bod") : TEXT("Chybí bod"),Left+16*U,Y+92*U,18,Accent);
		}
		Text(TEXT("XP    /    ruční záběr +1    •    prodej +3    •    prodej vozíkem +1    •    za zlato navíc +5"),Mid,Top+516*U,19,White,.5f);
		Hint = TEXT("[1–6]   Vylepšit talent       •       [T] nebo [Esc]   Zavřít");
	}
	else if (Shop)
	{
		const TCHAR* Names[] = { TEXT("Síla nástroje"),TEXT("Batoh"),TEXT("Tempo kopání"),TEXT("Rychlost chůze"),TEXT("Robotický vrták"),TEXT("Robotický vozík") };
		FMountainRun Next;
		Next.Escapes = R.Escapes;
		Next.Talents = R.Talents;
		Next.Levels = R.Levels;
		for (int i=1; i<4; ++i) if (Mountain::Price(i,R.Levels[i])) ++Next.Levels[i];
		Next.Drill = R.Drill + (R.BotPrice(0) ? 1 : 0);
		Next.Cart = R.Cart + (R.BotPrice(1) ? 1 : 0);
		Text(FString::Printf(TEXT("DÍLNA    /    [T]  Talenty    •    Body %d"),R.Points),X+28*U,Top+19*U,22,Mint);
		Text(R.Points ? FString::Printf(TEXT("[T]  Volné body talentů   %d"), R.Points) : FString(TEXT("[1–4]  Výbava      [5–6]  Roboti")),X+902*U,Top+23*U,19,White,1);
		for (int i=0; i<6; ++i)
		{
			const int Level = i<4 ? R.Levels[i] : i==4 ? R.Drill : R.Cart;
			const int64 Price = i<4 ? Mountain::Price(i,Level) : R.BotPrice(i-4);
			const bool Affordable = Price && R.Cash>=Price;
			const float Y = Top+(65+i*81)*U;
			Panel(X+28*U,Y,874*U,74*U,Slate);
			Panel(X+28*U,Y,4*U,74*U,i<4 ? Gold : Mint);
			Text(i == 0 ? FString::Printf(TEXT("[1]   %s   •   %d"),Names[0],Level) : FString::Printf(TEXT("[%d]   %s   •   %d / %d"),i+1,Names[i],Level,i<4 ? Mountain::Limit(i) : 10),X+49*U,Y+7*U,22,White);
			Text(ShopEffect(R,Next,i,Price>0),X+49*U,Y+41*U,18,Dim);
			Text(Price ? FString::Printf(TEXT("%lld Kč"),Price) : FString(TEXT("MAX")),X+882*U,Y+7*U,22,Affordable ? Gold : Dim,1);
			if (Price) Text(!Affordable ? TEXT("Málo peněz") : i>=4 && !Level ? TEXT("Koupit") : TEXT("Vylepšit"),X+882*U,Y+41*U,18,Affordable ? Mint : Dim,1);
		}
		if (Bag) Hint = FString::Printf(TEXT("[E]   Prodat celý batoh za %lld Kč"),Load);
		else if (R.Outside()) Hint = TEXT("Vrať se po kolejích k východu.");
		else if (!L && NextPrice && R.Cash>=NextPrice) Hint = TEXT("[1]   Kup první krumpáč. Pak se vrať po kolejích ke stěně.");
		else if (R.HasVein() && !R.VeinSequence) Hint = TEXT("U stěny zamiř na zlatý bod. Hrouda má trojnásobnou cenu.");
		else Hint = TEXT("Číslem nakoupíš. Od výkupu jdi po kolejích ke stěně.");
	}
	else if (Bag && (Bag >= R.Capacity() || (Nearby < 0 && (R.Outside() || !CanDig))))
		Hint = FString::Printf(TEXT("%sPo modrých šipkách k výkupu   •   %.1f m"),
			Bag>=R.Capacity() ? TEXT("Plný batoh   /   ") : TEXT(""),FVector::Dist2D(P,FVector(Mountain::Counter,0,0))/100);
	else if (Nearby >= 0 && R.Dirt[Nearby].bGold)
	{
		Hint = FString::Printf(TEXT("[E]   Sebrat zlato   •   %lld Kč a 5 XP navíc při prodeji"),R.Dirt[Nearby].Value);
		HintColor = Gold;
	}
	else if (OnGold)
	{
		Hint = TEXT("Kopni levým tlačítkem   •   3× vyšší cena a 5 XP navíc při prodeji");
		HintColor = Gold;
	}
	else if (Nearby >= 0)
		Hint = FString::Printf(TEXT("Drž [E] pro sběr   •   %lld Kč za hroudu   •   na zemi %d"),R.Dirt[Nearby].Value,Loose);
	else if (Closest && (R.Outside() || Full))
		Hint = FString::Printf(TEXT("Hlína %.1f m %s"),FVector::Dist2D(P,Closest->Pos)/100,Closest->Pos.X<P.X ? TEXT("směrem k výkupu") : TEXT("směrem ven"));
	else if (R.Outside())
		Hint = P.X < Mountain::Exit ? TEXT("Průchod je otevřený. Vyjdi na světlo!") :
			R.Dirt.Num() ? TEXT("Prodejte zbývající hlínu.") : !PC->HasAuthority() ? TEXT("Další horu zahájí hostitel.") :
			TEXT("[N]  Nová hora  •  lžička, 0 Kč, bez robotů  •  talenty zůstávají, +25 % síly");
	else if (Full) Hint = TEXT("Není místo na další hlínu. Prodejte náklad u výkupu.");
	else if (Intro && CanDig) Hint = TEXT("Drž levé tlačítko myši. Za 4 prodané hroudy si koupíš krumpáč.");
	else if (!CanDig && Intro) Hint = TEXT("Klávesou [W] přistup k hnědé stěně a zamiř na ni myší.");
	else if (CanDig && R.HasVein() && !R.VeinSequence) Hint = TEXT("Zamiř na zlatý bod a kopni levým tlačítkem. Zlato má 3× vyšší cenu.");
	else if (!CanDig) Hint = TEXT("Přistup k čelu tunelu a zamiř před sebe.");
	else if (!C->bFire && !R.HasVein()) Hint = TEXT("Drž levé tlačítko myši a kopej před sebe.");
	if (!Hint.IsEmpty())
	{
		const int FontSize = Hint.Len()>62 ? 21 : 23;
		const float Width = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Hint,HudFont(FontSize*U*.75f,true)).X+56*U;
		Panel(Mid-Width*.5f,H-101*U,Width,58*U,Ink);
		Text(Hint,Mid,H-87*U,FontSize,HintColor,.5f);
	}
	for (FToast& T : Toasts) T.T += GetWorld()->GetDeltaSeconds();
	Toasts.RemoveAll([](const FToast& T){ return T.T>3; });
	for (int i=0; i<2 && i<Toasts.Num(); ++i)
	{
		const FToast& Note = Toasts[Toasts.Num()-1-i];
		Text(Note.Msg,Mid,H-(145+32*i)*U,22,Note.Tone==2 ? Gold : Mint,.5f);
	}
}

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
	V->AddSlot().AutoHeight().Padding(2, 0, 0, 20)[Txt(TEXT("Uprostřed hory. V ruce lžička. Prokopej se ven."), 14, CDim, false)];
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
	V->AddSlot().AutoHeight().Padding(0,4,0,16)[Txt(
		TEXT("WASD   pohyb     /     mezerník   skok     /     levé tlačítko   kopání\n")
		TEXT("Drž E pro sběr. Po modrých šipkách dojdi k výkupu a stiskni E.\n")
		TEXT("Po prvním prodeji zamiř na zlatý bod. Jen ruční zásah dá zlato.\n")
		TEXT("U výkupu    1–4   výbava     /     5–6   roboti a jejich vylepšení\n")
		TEXT("R   zastavit či spustit vrták     /     F   poslat vozík k výkupu\n")
		TEXT("H   zaparkovat vozík po vyložení nebo ho znovu vyslat\n")
		TEXT("T   talenty a zakázka party     /     1–6   investovat bod\n")
		TEXT("N   další hora u východu. Úroveň, body a talenty zůstanou.\n")
		TEXT("Začneš s lžičkou, bez peněz a robotů. Získáš +25 % k základní síle."), 14, CWhite, false)];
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
	Menu = (Kind == 2 ? PauseMenu() : MainMenu());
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
	if (AKopGameMode* GM = AKopGameMode::Get(this))
	{
		if (!GM->Save()) { CloseMenu(); return; }
	}
	bLeaving = true;
	CloseMenu();
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/Menu"));
}

void AKopPC::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;
	if (GetWorld()->GetMapName().Contains(TEXT("Menu")))
	{
		ACameraActor* A = GetWorld()->SpawnActor<ACameraActor>(FVector(-180, -176, 176), FRotator(-9, 24, 0));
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
	if (!bLeaving && IsLocalController() && HasAuthority()) if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
	Super::EndPlay(R);
}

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
	On(EKeys::LeftMouseButton, [this](AKopChar* C) { C->bFire = !bTalents; });
	On(EKeys::LeftMouseButton, [](AKopChar* C) { C->bFire = false; }, IE_Released);
	On(EKeys::SpaceBar, [this](AKopChar* C) { if (!bTalents) C->Jump(); });
	On(EKeys::SpaceBar, [](AKopChar* C) { C->StopJumping(); }, IE_Released);
	On(EKeys::T, [this](AKopChar* C){ bTalents = !bTalents; C->bFire = false; });
	On(EKeys::E, [this](AKopChar* C){ if (!bTalents) C->ServerUse(0); });
	On(EKeys::N, [this](AKopChar* C){ if (!bTalents) C->ServerUse(5); });
	On(EKeys::R, [this](AKopChar* C){ if (!bTalents) C->ServerUse(8); });
	On(EKeys::F, [this](AKopChar* C){ if (!bTalents) C->ServerUse(9); });
	On(EKeys::H, [this](AKopChar* C){ if (!bTalents) C->ServerUse(16); });
	const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
	for (int i=0; i<6; ++i)
		On(Numbers[i], [this,i](AKopChar* C)
		{
			if (bTalents) C->ServerUse(10+i);
			else if (C->AtCounter()) C->ServerUse(i<4 ? i+1 : i+2);
		});
	FInputKeyBinding Esc(FInputChord(EKeys::Escape, false, false, false, false), IE_Pressed);
	Esc.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this] {
		if (MenuKind == 3) return;
		if (bTalents) bTalents = false;
		else if (Menu.IsValid()) CloseMenu();
		else OpenMenu(2);
	});
	InputComponent->KeyBindings.Add(Esc);
}

void AKopPC::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	if (MenuKind == 3)
	{
		if (AActor* V = GetViewTarget()) V->SetActorRotation(FRotator(-9 + FMath::Sin(GetWorld()->GetTimeSeconds() * .13f) * 1.5f, 24 + FMath::Sin(GetWorld()->GetTimeSeconds() * .09f) * 9, 0));
	}
	else if (AKopChar* C = Ch())
	{
		if (!Menu.IsValid() && !bTalents)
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
void AKopPC::ClientToast_Implementation(const FString& Msg, uint8 Tone)
{
	if (AKopHUD* H = Cast<AKopHUD>(GetHUD())) H->Toast(Msg, Tone);
	if (Tone == 2) Kop::Sfx2D(this, TEXT("S_Nope"), .4f);
}
