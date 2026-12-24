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
	case 0: return FString::Printf(TEXT("%s → %s za záběr"),*Mountain::Number(R.Power()),*Mountain::Number(R.PowerAt(R.Levels[0]+1)));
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
	const int Side = C->Side;
	const FLinearColor East(.34f,.76f,1), West(1.f,.32f,.11f);
	const FMountainRun& R = G->ForSide(Side);
	for (FToast& T : Toasts) T.T += GetWorld()->GetDeltaSeconds();
	Toasts.RemoveAll([](const FToast& T){ return T.T>3; });
	if (G->Locked())
	{
		Panel(Mid-400*U,H*.5f-112*U,800*U,224*U,Ink);
		Text(Side ? TEXT("ZÁPAD   /   ORANŽOVÝ TUNEL") : TEXT("VÝCHOD   /   MODRÝ TUNEL"),Mid,H*.5f-88*U,23,Side ? West : East,.5f);
		Text(G->StartIn < 0 ? FString(TEXT("Čekáme na oba hráče")) : FString::FromInt(G->StartIn),Mid,H*.5f-40*U,42,White,.5f);
		const TCHAR* WaitHint = PC->HasAuthority() ? TEXT("[Esc]  Kód pro kámoše   •   Obě strany čekají") :
			TEXT("Počkej na načtení obou tunelů.");
		Text(G->StartIn < 0 ? WaitHint : TEXT("Vykopej tunel a jako první vyběhni na světlo!"),Mid,H*.5f+52*U,21,Mint,.5f);
		return;
	}
	if (PC->bFleet)
	{
		if (PC->bCrew) DrawCrew(R,PC);
		else DrawFleet(R,PC);
		return;
	}
	// Each team's simulation runs towards local +X. Project only world positions.
	const FVector P = Mountain::WorldPoint(C->GetActorLocation(),Side);
	int64 Load;
	const int Bag = R.Bag(C->ColorIx,&Load);
	const int64 BagPay = R.SaleValue(Bag,Load);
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
	Text(FString::Printf(TEXT("%lld,%09lld %%"),R.Dug/1000000000LL,R.Dug%1000000000LL),42*U,60*U,30,White);
	if (Milestone)
	{
		// During the first trips a single swing barely moves the mountain percentage.
		Text(FString::Printf(TEXT("HORA %d    /    %s"),R.Escapes+1,Milestone->Name),42*U,35*U,18,Gold);
		Text(FString::Printf(TEXT("+%d XP"),Milestone->Bonus),427*U,35*U,18,Mint,1);
		const int64 Target = Milestone->Threshold;
		const FString Label = Target>=1000000000 ? FString::Printf(TEXT("%lld mld."),Target/1000000000LL) :
			Target>=1000000 ? FString::Printf(TEXT("%lld mil."),Target/1000000LL) : Mountain::Number(Target);
		Text(TEXT("Cíl  ")+Label,427*U,70*U,17,Dim,1);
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
	Text(TEXT("Síla  ")+Mountain::Number(R.Crew.Strike(R.Power())),427*U,122*U,18,Gold,1);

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
		Text(TEXT("Odměna"),Mid-190*U,119*U,18,Dim);
		Text(FString::Printf(TEXT("+%s    •    +%d XP"),*Mountain::Money(R.OrderPay()),R.OrderXP()),Mid+190*U,119*U,18,Mint,1);
	}
	else
	{
		const float Y = (R.HasOrder() ? 119 : 80)*U;
		Text(PC->bTalents ? TEXT("[T]  Zavřít") : R.HasOrder() ? TEXT("[T]  Talenty a zakázka") : TEXT("[T]  Talenty"),Mid-190*U,Y,18,Dim);
		Text(FString::Printf(TEXT("Volné body  %d"),R.Points),Mid+190*U,Y,18,R.Points ? Gold : Dim,1);
	}

	Panel(W-447*U,22*U,425*U,142*U,Ink);
	Text(G->bRace ? (Side ? TEXT("ZÁPAD") : TEXT("VÝCHOD")) : TEXT("POKLADNA"),W-427*U,42*U,18,G->bRace ? (Side ? West : East) : Dim);
	Text(Mountain::Money(R.Cash),W-42*U,34*U,R.Cash>=10000000000LL ? 23 : 27,Mint,1);
	Text(FString::Printf(TEXT("Batoh  %d / %d"),Bag,R.Capacity()),W-427*U,78*U,20,Bag>=R.Capacity() ? Gold : White);
	Text(Mountain::Money(BagPay),W-42*U,78*U,20,White,1);
	const int64 NextPrice = Mountain::Price(0,L);
	if (NextPrice && !R.Outside())
	{
		const float Fill = FMath::Min(1.f, float(R.Cash+BagPay)/float(NextPrice));
		Text(TEXT("Další síla   /   ")+Mountain::Money(NextPrice),W-42*U,111*U,18,Fill>=1 ? Mint : Dim,1);
		Panel(W-427*U,144*U,385*U,5*U,Track);
		if (Fill>0) Panel(W-427*U,144*U,385*U*Fill,5*U,Mint);
	}
	else Text(R.Outside() ? TEXT("Průchod otevřen") : TEXT("Maximální síla nástroje"),W-42*U,116*U,19,Gold,1);
	if (FreeView)
	{
		const FRobotFleet& Fleet = R.Fleet;
		const float FleetTop = (R.HasOrder() ? 174 : 130)*U;
		Panel(Mid-210*U,FleetTop,420*U,50*U,Ink);
		Text(FString::Printf(TEXT("[B]  Flotila   %d / %d"),Fleet.Total(),FRobotFleet::MaxUnits),Mid-190*U,FleetTop+11*U,19,White);
		const bool Hot = Fleet.Heat>70.f;
		const bool Shortage = Fleet.Demand()>Fleet.Supply();
		const FString Status = Hot ? TEXT("Přehřátí") : Shortage ? TEXT("Chybí proud") :
			Fleet.Boost>0 ? FString::Printf(TEXT("Turbo  %d s"),FMath::CeilToInt(Fleet.Boost)) :
			Fleet.Total() ? FString::Printf(TEXT("Výkon  %.0f %%"),100.f*Fleet.Efficiency()) : TEXT("Koupit roboty");
		Text(Status,Mid+190*U,FleetTop+11*U,18,Hot || Shortage ? Gold : Mint,1);
		const float CrewY = (R.Drill && R.Cart ? 268 : R.Drill || R.Cart ? 234 : 174)*U;
		const FShiftCrew& Crew = R.Crew;
		Panel(22*U,CrewY,425*U,50*U,Ink);
		Text(FString::Printf(TEXT("[V]  Parta   %d / 24"),Crew.Size()),42*U,CrewY+11*U,19,White);
		const FString Boost = Crew.Rush>0 ? FString::Printf(TEXT("+%d %% síly   %d s"),Crew.RallyPercent(),FMath::CeilToInt(Crew.Rush)) :
			Crew.Size() ? FString::Printf(TEXT("Nosiči   %d"),Crew.Owned[FShiftCrew::Porter]) : TEXT("Výbava a nábor");
		Text(Boost,427*U,CrewY+11*U,18,Crew.Rush>0 ? Gold : Mint,1);
		if (Crew.BlastPower() && !R.Outside())
		{
			const bool Ready = Crew.Sparks>=4;
			Panel(22*U,CrewY+51*U,425*U,51*U,Ink);
			Text(FString::Printf(TEXT("[Q]  Odstřel   ×%d"),Crew.BlastPower()),42*U,CrewY+63*U,18,Ready ? Gold : Dim);
			for (int j=0; j<12; ++j)
				Panel((237+j*15+j/4*6)*U,CrewY+72*U,11*U,10*U,j<Crew.Sparks ? Gold : Track);
		}
		if (G->bRace)
		{
			const FMountainRun& Rival = G->Other(Side);
			Panel(W-447*U,174*U,425*U,119*U,Ink);
			Text(Side ? TEXT("SOUPEŘ   /   VÝCHOD") : TEXT("SOUPEŘ   /   ZÁPAD"),W-427*U,185*U,17,Side ? East : West);
			Text(FString::Printf(TEXT("%lld,%09lld %%"),Rival.Dug/1000000000LL,Rival.Dug%1000000000LL),W-42*U,183*U,19,White,1);
			const TCHAR* Standing = G->Winner>=0 ? (G->Winner==Side ? TEXT("Vyhráli jste!") : TEXT("Vyhrál soupeř")) :
				R.Dug==Rival.Dug ? TEXT("Vyrovnáno") : R.Dug>Rival.Dug ? TEXT("Vedete") : TEXT("Vede soupeř");
			const bool Ahead = G->Winner>=0 ? G->Winner==Side : R.Dug>=Rival.Dug;
			Text(Standing,W-427*U,217*U,19,Ahead ? Mint : Gold);
			const FString RaceInfo = G->Votes ? TEXT("Hlasování u pultu") : G->Winner>=0 || G->EastWins || G->WestWins ?
				FString::Printf(TEXT("Východ %d   /   Západ %d"),G->EastWins,G->WestWins) :
				Side ? TEXT("Kopejte na západ") : TEXT("Kopejte na východ");
			Text(RaceInfo,W-42*U,218*U,18,Dim,1);
			Text(FString::Printf(TEXT("Čas   %02d:%02d:%02d"),G->RaceSeconds/3600,(G->RaceSeconds/60)%60,G->RaceSeconds%60),W-427*U,252*U,18,White);
			Text(FString::Printf(TEXT("Roboti %d   /   Lidé %d"),Rival.Fleet.Total(),Rival.Crew.Size()),W-42*U,252*U,18,Dim,1);
		}
		const float CY = H*.5f;
		Panel(Mid-5*U,CY-5*U,10*U,10*U,Ink);
		Panel(Mid-3*U,CY-3*U,6*U,6*U,OnGold ? Gold : CanDig ? Mint : White);
		if (OnGold)
		{
			for (int Sign : {-1,1})
			{
				Panel(Mid+(Sign*14-4)*U,CY-1.5f*U,8*U,3*U,Gold);
				Panel(Mid-1.5f*U,CY+(Sign*14-4)*U,3*U,8*U,Gold);
			}
			Text(TEXT("×3"),Mid,CY+24*U,19,Gold,.5f);
		}
		else if (R.HasVein() && !Full && !R.Outside())
		{
			FVector2D Vein;
			if (PC->ProjectWorldLocationToScreen(Mountain::WorldPoint(R.VeinCenter(),Side),Vein) &&
				Vein.X>36*U && Vein.X<W-36*U && Vein.Y>265*U && Vein.Y<H-190*U)
			{
				// Leave the actual impact point visible.
				for (int Sign : {-1,1})
					Panel(Vein.X+(Sign*16-1.5f)*U,Vein.Y-7*U,3*U,14*U,Gold);
			}
		}
		if (R.Drill || R.Cart) Panel(22*U,174*U,425*U,(R.Drill && R.Cart ? 84 : 50)*U,Ink);
		if (R.Drill)
		{
			Text(FString::Printf(TEXT("Robotický vrták +%d"),R.Drill),42*U,185*U,19,White);
			Text(R.Outside() ? TEXT("Hotovo") : R.bDrillPaused ? TEXT("[R]  Spustit") :
				!G->AugerRunning(Side) ? TEXT("Čeká na odvoz") : TEXT("[R]  Zastavit"),427*U,185*U,19,R.bDrillPaused ? Gold : Mint,1);
		}
		if (R.Cart)
		{
			const float Y = (R.Drill ? 219 : 185)*U;
			Text(FString::Printf(TEXT("Vozík +%d    •    %d / %d"),R.Cart,Cargo,R.CartCapacity()),42*U,Y,19,White);
			Text(R.bCartParked ? (Cargo ? TEXT("Parkuje po vyložení") : TEXT("[H]  Spustit")) :
				G->Returning(Side) ? TEXT("K výkupu") : Cargo ? TEXT("[F]  Odvézt") : TEXT("[H]  Zaparkovat"),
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
		if (FreeView && PC->ProjectWorldLocationToScreen(Mountain::WorldPoint(Target,Side),Screen) && Screen.Y > 265*U && Screen.Y < H-210*U &&
			Screen.X>90*U && Screen.X<W-90*U && (FMath::Abs(Screen.X-Mid)>100*U || FMath::Abs(Screen.Y-H*.5f)>60*U))
			Text(Name,Screen.X,Screen.Y,18,Col,.5f);
	};
	if (G->bRace && FreeView)
	{
		if (R.Outside() && P.X < Mountain::Exit) Marker(FVector(Mountain::Exit,0,234),TEXT("CÍL"),Gold);
		for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
		{
			if (*It == C || It->ColorIx < 0) continue;
			const FVector Head = Mountain::WorldPoint(It->GetActorLocation(),Side) + FVector(0,0,118);
			const APlayerState* PS = It->GetPlayerState();
			if (PS && FVector::DistSquared(Head,P) < 2250.*2250.)
				Marker(Head,*PS->GetPlayerName().Left(16),It->Side ? West : East);
		}
	}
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
		Text(TEXT("XP    /    ruční záběr +1    •    batoh +3    •    automatický odvoz +1    •    zlato navíc +5"),Mid,Top+516*U,19,White,.5f);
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
		Text(TEXT("DÍLNA   /   [V] Parta   /   [B] Flotila   /   [T] Talenty"),X+28*U,Top+19*U,22,Mint);
		Text(R.Points ? FString::Printf(TEXT("[T]  Volné body talentů   %d"), R.Points) : FString(TEXT("[1–4]  Výbava      [5–6]  Roboti")),X+902*U,Top+23*U,19,White,1);
		for (int i=0; i<6; ++i)
		{
			const int Level = i<4 ? R.Levels[i] : i==4 ? R.Drill : R.Cart;
			const int64 Price = i<4 ? Mountain::Price(i,Level) : R.BotPrice(i-4);
			const bool Affordable = Price && R.Cash>=Price;
			const float Y = Top+(65+i*81)*U;
			Panel(X+28*U,Y,874*U,74*U,Slate);
			Panel(X+28*U,Y,4*U,74*U,i<4 ? Gold : Mint);
			const int Cap = FMath::Max(Level,i<4 ? Mountain::Limit(i) : 10);
			Text(FString::Printf(TEXT("[%d]   %s   •   %d / %d"),i+1,Names[i],Level,Cap),X+49*U,Y+7*U,22,White);
			Text(ShopEffect(R,Next,i,Price>0).Replace(TEXT("."),TEXT(",")),X+49*U,Y+41*U,18,Dim);
			Text(Price ? Mountain::Money(Price) : FString(TEXT("MAX")),X+882*U,Y+7*U,22,Affordable ? Gold : Dim,1);
			if (Price) Text(!Affordable ? TEXT("Chybí ")+Mountain::Money(Price-R.Cash) : FString(i>=4 && !Level ? TEXT("Koupit") : TEXT("Vylepšit")),X+882*U,Y+41*U,18,Affordable ? Mint : Dim,1);
		}
		if (Bag) Hint = TEXT("[E]   Prodat batoh za ")+Mountain::Money(BagPay);
		else if (G->bRace && G->Winner>=0) Hint = G->Winner==Side ? TEXT("Vyhráli jste! Oba týmy můžou hlasovat pro další horu.") : TEXT("Vyhrál soupeř. Oba týmy můžou hlasovat pro další horu.");
		else if (G->bRace && R.Outside()) Hint = Side ? TEXT("Utíkej západním tunelem na světlo!") : TEXT("Utíkej východním tunelem na světlo!");
		else if (R.Outside()) Hint = TEXT("Vrať se po kolejích k východu.");
		else if (!L && NextPrice && R.Cash>=NextPrice) Hint = TEXT("[1]   Kup první krumpáč. Pak se vrať po kolejích ke stěně.");
		else if (R.HasVein() && !R.VeinSequence) Hint = TEXT("U stěny zamiř na zlatý bod. Hrouda má trojnásobnou cenu.");
		else Hint = Side ? TEXT("Od výkupu se vrať do oranžového tunelu na západě.") : TEXT("Od výkupu se vrať do modrého tunelu na východě.");
	}
	else if (G->bRace && G->Winner>=0)
		Hint = TEXT("U společného výkupu hlasujte klávesou [N] pro další horu.");
	else if (P.X < Mountain::Counter)
		Hint = Side ? TEXT("Vrať se přes výkup do oranžového tunelu na západě.") : TEXT("Vrať se přes výkup do modrého tunelu na východě.");
	else if (G->bRace && R.Outside())
	{
		Hint = FString::Printf(TEXT("Utíkej na světlo! Vyhraje první tým venku.   •   %.1f m"),FMath::Max(0.,Mountain::Exit-P.X)/100.);
		HintColor = Gold;
	}
	else if (Bag && (Bag >= R.Capacity() || (Nearby < 0 && (R.Outside() || !CanDig))))
		Hint = FString::Printf(TEXT("%sPo %s šipkách k výkupu   •   %.1f m"),
			Bag>=R.Capacity() ? TEXT("Plný batoh   /   ") : TEXT(""),Side ? TEXT("oranžových") : TEXT("modrých"),
			FVector::Dist2D(P,FVector(Mountain::Counter,0,0))/100);
	else if (OnGold && R.Crew.Sparks>=4)
	{
		Hint = FString::Printf(TEXT("[Q]   Odstřel do zlata   •   %d× síla a 3× cena"),R.Crew.BlastPower());
		HintColor = Gold;
	}
	else if (Nearby >= 0 && R.Dirt[Nearby].bGold)
	{
		Hint = FString::Printf(TEXT("[E]   Sebrat zlato   •   %s a 5 XP navíc při prodeji"),*Mountain::Money(R.Dirt[Nearby].Value));
		HintColor = Gold;
	}
	else if (OnGold)
	{
		Hint = TEXT("Kopni levým tlačítkem   •   3× vyšší cena a 5 XP navíc při prodeji");
		HintColor = Gold;
	}
	else if (Nearby >= 0)
		Hint = FString::Printf(TEXT("Drž [E] pro sběr   •   %s za hroudu   •   na zemi %d"),*Mountain::Money(R.Dirt[Nearby].Value),Loose);
	else if (Closest && (R.Outside() || Full))
		Hint = FString::Printf(TEXT("Hlína %.1f m %s"),FVector::Dist2D(P,Closest->Pos)/100,Closest->Pos.X<P.X ? TEXT("směrem k výkupu") : TEXT("směrem ven"));
	else if (R.Outside())
	{
		const bool InTransit = R.InTransit();
		Hint = P.X < Mountain::Exit ? TEXT("Průchod je otevřený. Vyjdi na světlo!") :
			R.Dirt.Num() ? TEXT("Prodejte zbývající hlínu.") : InTransit ? TEXT("Počkej na vyložení posledního nákladu.") :
			TEXT("[N]  Nová hora  •  lžička, 0 Kč, bez party a robotů  •  talenty zůstávají, +25 % síly");
	}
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
	if (Shop && G->bRace)
	{
		const bool Voted = (G->Votes & (1<<Side)) != 0;
		const TCHAR* Vote = Voted ? TEXT("[N]  Zrušit náš hlas") : G->Votes ? TEXT("[N]  Potvrdit návrh soupeře") : TEXT("[N]  Navrhnout nový závod");
		const TCHAR* Reset = G->Winner<0 ? TEXT("Ztratíte partu, výbavu, roboty i peníze. Bez bonusu.") :
			TEXT("Začnete se lžičkou, bez party, robotů a peněz.");
		Panel(Mid-482*U,H-42*U,964*U,36*U,Ink);
		Text(FString::Printf(TEXT("%s    •    %s"),Vote,Reset),Mid,H-37*U,19,Gold,.5f);
	}
	for (int i=0; i<(FreeView ? 2 : 1) && i<Toasts.Num(); ++i)
	{
		const FToast& Note = Toasts[Toasts.Num()-1-i];
		const float ToastY = H-(142+33*i)*U;
		const float ToastW = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Note.Msg,HudFont(15*U,true)).X+36*U;
		Panel(Mid-ToastW*.5f,ToastY-2*U,ToastW,31*U,Ink);
		Text(Note.Msg,Mid,ToastY,20,Note.Tone==2 ? Gold : Mint,.5f);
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
	V->AddSlot().AutoHeight().Padding(2, 0, 0, 20)[Txt(TEXT("Jeden výkup. Dva tunely. Kdo se dřív prokope ven?"), 14, CDim, false)];
	const bool bSteam = GI->SteamReady();
	if (!GI->NetError.IsEmpty()) V->AddSlot().AutoHeight().Padding(0, 0, 0, 14)[Txt(GI->NetError, 13, FLinearColor(1, .4f, .25f))];
	V->AddSlot().AutoHeight()[Txt(TEXT("Tvoje jméno"), 12, CDim)];
	V->AddSlot().AutoHeight().Padding(0, 4, 0, 18)[SNew(SEditableTextBox).Font(EditFont()).Padding(FMargin(10, 8)).Text(FText::FromString(GI->PlayerName)).OnTextChanged_Lambda([W](const FText& T) { if (W.IsValid()) W->PlayerName = T.ToString(); })];
	const bool bDuel = UKopGameInstance::HasSave(true);
	V->AddSlot().AutoHeight().Padding(0,0,0,8)[Button(bDuel ? TEXT("Pokračovat v závodě 1 na 1") : TEXT("Hostovat závod 1 na 1"),
		[W,bDuel] { if (W.IsValid()) W->Host(bDuel,true); }, true)];
	if (UKopGameInstance::HasSave())
	{
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Button(TEXT("Pokračovat v běžné hře"), [W] { if (W.IsValid()) W->Host(true); }, true)];
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 20)[Button(TEXT("Nová hra (přepíše běžnou pozici)"), [W] { if (W.IsValid()) W->Host(false); })];
	}
	else V->AddSlot().AutoHeight().Padding(0, 0, 0, 20)[Button(TEXT("Nová hra pro jednoho i s kámoši"), [W] { if (W.IsValid()) W->Host(false); }, true)];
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
	else V->AddSlot().AutoHeight().Padding(0, 0, 0, 20)[Txt(TEXT("Pro hru přes kód spusť Steam a restartuj hru. V místní síti stačí IP adresa."), 13, FLinearColor(1, .6f, .3f))];
	V->AddSlot().AutoHeight()[Txt(TEXT("Kód hostitele nebo IP adresa v místní síti"), 12, CDim)];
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
			[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12)).ColorAndOpacity(CDim).Text_Lambda([W] { return FText::FromString(W.IsValid() && W->bLan ? TEXT("Místní síť přes IP   •   změnit") : TEXT("Steam přes kód   •   změnit")); })]
		];
	V->AddSlot().AutoHeight()[Button(TEXT("Konec"), [this] { UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); })];
	return SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90, 0, 0, 0)[SNew(SBox).WidthOverride(520)[SNew(SBorder).BorderImage(Card()).Padding(FMargin(32, 26))[V]]];
}

TSharedRef<SWidget> AKopPC::PauseMenu()
{
	const AKopState* G = AKopState::Get(this);
	const bool Race = G && G->bRace;
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 14)[Txt(TEXT("Nabídka hry"), 28, CGold)];
	if (HasAuthority())
	{
		UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
		const FString Code = GI && !GI->bLan ? GI->MyCode() : FString();
		V->AddSlot().AutoHeight()[Txt(Code.IsEmpty() ? TEXT("Kámoš se připojí přes jednu z těchto adres") : TEXT("Kód pro připojení kámoše"), 13, CDim, false)];
		V->AddSlot().AutoHeight().Padding(0, 2, 0, 6)[Txt(Code.IsEmpty() ? MyIPs() : Code, Code.IsEmpty() ? 15 : 28, CWhite)];
		if (!Code.IsEmpty()) V->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 14)[Button(TEXT("Zkopírovat kód"), [Code] { FPlatformApplicationMisc::ClipboardCopy(*Code); }, false, 13)];
	}
	if (Race && G->BestSeconds)
		V->AddSlot().AutoHeight()[Txt(FString::Printf(TEXT("Východ %d   /   Západ %d     •     Rekord   %02d:%02d:%02d"),
			G->EastWins,G->WestWins,G->BestSeconds/3600,(G->BestSeconds/60)%60,G->BestSeconds%60),16,CGold)];
	V->AddSlot().AutoHeight()[Txt(TEXT("Ovládání"), 14, CGold)];
	V->AddSlot().AutoHeight().Padding(0,4,0,16)[Txt(
		TEXT("WASD   pohyb     /     mezerník   skok     /     levé tlačítko   kopání\n")
		TEXT("Drž E pro sběr. Po šipkách dojdi k výkupu a stiskni E.\n")
		TEXT("Zamiř na zlatý bod. Zlato má trojnásobnou cenu.\n")
		TEXT("U výkupu    1–4   výbava     /     5–6   vrták a vozík\n")
		TEXT("R   vrták     /     F   odvézt náklad     /     H   zaparkovat či vyslat vozík\n")
		TEXT("B   flotila     /     V   parta a výbava     /     1–8   výběr     /     Enter   nákup\n")
		TEXT("U   výcvik či výzkum     /     Q   odstřel po 4 zásazích zlata\n")
		TEXT("T   talenty a zakázka party     /     1–6   investovat bod"), 14, CWhite, false)];
	V->AddSlot().AutoHeight().Padding(0,0,0,14)[Txt(Race ?
		TEXT("Vyhraje první tým v cíli. K odvetě se oba vraťte k výkupu a do 45 s stiskněte [N]. Nové kolo smaže partu, výbavu, roboty i peníze. Před cílem bez bonusu.") :
		TEXT("[N] za východem zahájí další horu. Zůstanou ti talenty, úroveň a body. Začneš se lžičkou, bez party, peněz a robotů, s bonusem +25 % k základní síle."), 13, CDim, false)];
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
	On(EKeys::LeftMouseButton, [this](AKopChar* C) { C->bFire = !bTalents && !bFleet; });
	On(EKeys::LeftMouseButton, [](AKopChar* C) { C->bFire = false; }, IE_Released);
	On(EKeys::SpaceBar, [this](AKopChar* C) { if (!bTalents && !bFleet) C->Jump(); });
	On(EKeys::SpaceBar, [](AKopChar* C) { C->StopJumping(); }, IE_Released);
	On(EKeys::T, [this](AKopChar* C){ bFleet = false; bTalents = !bTalents; C->bFire = false; C->StopJumping(); });
	auto Management = [&](FKey Key, bool bPeople)
	{
		On(Key,[this,bPeople](AKopChar* C)
		{
			bTalents = false;
			bFleet = !bFleet || bCrew!=bPeople;
			bCrew = bPeople;
			C->bFire = false;
			C->StopJumping();
		});
	};
	Management(EKeys::B,false);
	Management(EKeys::V,true);
	auto Gameplay = [&](FKey K, int32 Action)
	{
		On(K, [this,Action](AKopChar* C){ if (!bTalents && !bFleet) C->ServerUse(Action); });
	};
	Gameplay(EKeys::E,0);
	Gameplay(EKeys::N,5);
	Gameplay(EKeys::R,8);
	Gameplay(EKeys::F,9);
	Gameplay(EKeys::H,16);
	Gameplay(EKeys::Q,18);
	const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight };
	for (int i=0; i<8; ++i)
		On(Numbers[i], [this,i](AKopChar* C)
		{
			if (bFleet) { (bCrew ? CrewRow : FleetRow) = i; return; }
			if (i >= 6) return;
			if (bTalents) C->ServerUse(10+i);
			else if (C->AtCounter()) C->ServerUse(i<4 ? i+1 : i+2);
		});
	auto SelectRow = [this](int Step)
	{
		if (!bFleet) return;
		int32& Row = bCrew ? CrewRow : FleetRow;
		Row = (Row+Step+8)%8;
	};
	On(EKeys::Up, [SelectRow](AKopChar*){ SelectRow(-1); });
	On(EKeys::Down, [SelectRow](AKopChar*){ SelectRow(1); });
	auto FleetCommand = [&](FKey K, int32 Action, bool bUseSelection = true)
	{
		On(K, [this,Action,bUseSelection](AKopChar* C)
		{
			if (!bFleet) return;
			if (!bCrew) C->ServerUse(Action + (bUseSelection ? FleetRow : 0));
			else if (Action==20) C->ServerUse(70+CrewRow);
			else if (Action==30 && CrewRow<4) C->ServerUse(80+CrewRow);
			else if (Action==40 && CrewRow<2) C->ServerUse(90+CrewRow);
		});
	};
	FleetCommand(EKeys::Enter,20);
	FleetCommand(EKeys::Add,20);
	FleetCommand(EKeys::K,60);
	FleetCommand(EKeys::U,30);
	FleetCommand(EKeys::X,40);
	FleetCommand(EKeys::O,50,false);
	FleetCommand(EKeys::P,51,false);
	FInputKeyBinding Esc(FInputChord(EKeys::Escape, false, false, false, false), IE_Pressed);
	Esc.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this] {
		if (MenuKind == 3) return;
		if (bFleet) bFleet = false;
		else if (bTalents) bTalents = false;
		else if (Menu.IsValid()) CloseMenu();
		else OpenMenu(2);
	});
	InputComponent->KeyBindings.Add(Esc);
}

void AKopPC::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	const AKopState* Match = AKopState::Get(this);
	if (!bReadySent && IsLocalController() && Ch() && Ch()->ColorIx >= 0 && Match &&
		Match->East && Match->West && Match->East->Face && Match->West->Face)
	{
		bReadySent = true;
		ServerReadyForRace();
	}
	if (Match && Match->Locked() && Ch())
	{
		bFleet = bTalents = Ch()->bFire = false;
		return;
	}
	if (MenuKind == 3)
	{
		if (AActor* V = GetViewTarget()) V->SetActorRotation(FRotator(-9 + FMath::Sin(GetWorld()->GetTimeSeconds() * .13f) * 1.5f, 24 + FMath::Sin(GetWorld()->GetTimeSeconds() * .09f) * 9, 0));
	}
	else if (AKopChar* C = Ch())
	{
		if (!Menu.IsValid() && !bTalents && !bFleet)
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
