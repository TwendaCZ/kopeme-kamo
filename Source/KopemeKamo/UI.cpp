#include "Kop.h"
#include "Pic.h"
#include "UiKit.h"
#include "Widgets/Images/SImage.h"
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

// One description of every row in the base windows. Drawing, clicking and number keys all use it.
struct FStationRow
{
	FString Name, Info, Price, Button;
	int32 Action = 0;
	bool bOk = false;
	FLinearColor Tint = FLinearColor(1,.65f,.14f);
};

using Kop::LaneName;

static bool StationRow(const AKopState* Match, int32 Side, int32 Bagged, int64 Load, int Kind, int i, FStationRow& Out)
{
	const AMountainSide* G = Match ? Match->LaneFor(Side) : nullptr;
	if (!G) return false;
	const FMountainRun& R = G->Run;
	const FLinearColor Mint(.24f,1,.84f), Blue(.3f,.65f,1.f), Rusty(1.f,.42f,.2f);
	auto Money = [](int64 V) { return Kop::Num(V) + TEXT(" Kč"); };
	auto Missing = [&R](int64 Cost, int Steel, int Parts)
	{
		if (R.Stock[3] < Steel) return FString::Printf(TEXT("Chybí ocel: %d"),Steel-R.Stock[3]);
		if (R.Stock[4] < Parts) return FString::Printf(TEXT("Chybí součástky: %d"),Parts-R.Stock[4]);
		return FString(R.Cash < Cost ? TEXT("Málo peněz") : TEXT(""));
	};
	auto Buy = [&](int64 Cost, int Steel, int Parts, const TCHAR* Verb)
	{
		if (!Cost) { Out.Price = TEXT("Hotovo"); Out.Button = TEXT("Nejvyšší stupeň"); return; }
		Out.Price = Money(Cost);
		if (Steel) Out.Price += FString::Printf(TEXT("  +  %d ocel"),Steel);
		if (Parts) Out.Price += FString::Printf(TEXT("  +  %d součástek"),Parts);
		const FString Why = Missing(Cost,Steel,Parts);
		Out.bOk = Why.IsEmpty();
		Out.Button = Out.bOk ? FString(Verb) : Why;
	};
	switch (Kind)
	{
	case 4: // sale
		if (i == 0) { Out = { TEXT("Batoh"), Bagged ? FString::Printf(TEXT("%d kusů, i se surovinami"),Bagged) : FString(TEXT("Je prázdný")), Money(Load), TEXT("Prodat"), 0, Bagged > 0 }; return true; }
		if (i == 1) { Out = { TEXT("Ocel ze skladu"), FString::Printf(TEXT("%d kusů. Hodí se i na výztuže a stavby."),R.Stock[3]), Money(R.StockValue[3]), TEXT("Prodat vše"), 123, R.Stock[3] > 0, Rusty }; return true; }
		if (i == 2) { Out = { TEXT("Součástky ze skladu"), FString::Printf(TEXT("%d kusů. Hodí se i na roboty a stavby."),R.Stock[4]), Money(R.StockValue[4]), TEXT("Prodat vše"), 124, R.Stock[4] > 0, Blue }; return true; }
		if (i == 3 && Match->bRace)
		{
			const bool Voted = (Match->Votes & (1<<Side)) != 0;
			Out = { TEXT("Nový závod"), Match->Winner < 0 ? TEXT("Oba přijdete o výbavu, roboty i peníze") : TEXT("Oba začnete znovu na nové hoře"), Voted ? TEXT("Čeká na soupeře") : TEXT(""), Voted ? TEXT("Zrušit návrh") : Match->Votes ? TEXT("Potvrdit návrh") : TEXT("Navrhnout"), 5, true, Mint };
			return true;
		}
		return false;
	case 5: // furnace
		if (i < 2)
		{
			const bool bOn = R.Mode == i+1;
			Out.Name = i ? TEXT("Vyrábět součástky") : TEXT("Tavit ocel");
			Out.Info = i ? TEXT("2 ocel + 1 krystal  =  1 součástka, trojnásobná cena") : TEXT("2 železo + 1 uhlí  =  1 ocel, trojnásobná cena");
			Out.Price = R.Job == i+1 && !bOn ? TEXT("Dokončuje poslední kus") : R.Job == i+1 ? FString::Printf(TEXT("Hotovo z %d %%"),FMath::Clamp(int(100*G->JobTime/R.JobLength()),0,99)) : !bOn ? TEXT("Vypnuto") : TEXT("Čeká na suroviny");
			Out.Button = bOn ? TEXT("Vypnout") : TEXT("Zapnout");
			Out.Action = 121+i;
			Out.bOk = true;
			Out.Tint = i ? Blue : Rusty;
			return true;
		}
		if (i == 2)
		{
			Out.Name = FString::Printf(TEXT("Lepší pec    %d / 5"),R.Furnace);
			Out.Info = TEXT("Každý stupeň výrobu zrychlí");
			Out.Action = 125;
			Buy(R.FurnacePrice(),0,0,TEXT("Vylepšit"));
			return true;
		}
		return false;
	case 6: // workshop
	{
		if (i > 3) return false;
		const TCHAR* Names[] = { TEXT("Síla nástroje"), TEXT("Batoh"), TEXT("Rychlost kopání"), TEXT("Rychlost chůze") };
		FMountainRun Next = R;
		Next.Levels[i] = FMath::Min(Next.Levels[i]+1,Mountain::Limit(i));
		Out.Name = FString::Printf(TEXT("%s    %d"),Names[i],R.Levels[i]);
		Out.Info = i == 0 ? FString::Printf(TEXT("%lld  →  %lld za jeden záběr"),R.Power(),Next.Power()) :
			i == 1 ? FString::Printf(TEXT("Unese  %d  →  %d"),R.Capacity(),Next.Capacity()) :
			i == 2 ? FString::Printf(TEXT("%.1f  →  %.1f záběru za sekundu"),1/R.SwingDelay(),1/Next.SwingDelay()) :
			FString::Printf(TEXT("%.1f  →  %.1f m/s"),R.WalkSpeed()/100,Next.WalkSpeed()/100);
		Out.Action = i+1;
		Buy(Mountain::Price(i,R.Levels[i]),i ? 0 : R.SteelFor(R.Levels[0]),0,TEXT("Koupit"));
		return true;
	}
	case 7: // robots
	{
		if (i > 5) return false;
		const bool bCart = i%2 != 0;
		const int Level = bCart ? R.Cart : R.Drill;
		Out.Tint = bCart ? Mint : FLinearColor(1,.65f,.14f);
		if (i < 2)
		{
			Out.Name = FString::Printf(TEXT("%s    %d / 10"),bCart ? TEXT("Vozík") : TEXT("Vrták"),Level);
			Out.Info = bCart ? TEXT("Sbírá a vozí. Hlínu prodá, suroviny dá do skladu.") : TEXT("Sám kope v chodbě, kterou mu určíš.");
			Out.Action = 6+i;
			Buy(R.BotPrice(i),0,R.PartsFor(i),Level ? TEXT("Vylepšit") : TEXT("Koupit"));
			return true;
		}
		Out.bOk = Level > 0 && (i != 4 || !R.Outside());
		if (i < 4)
		{
			Out.Name = bCart ? TEXT("Kde vozí vozík") : TEXT("Kde kope vrták");
			Out.Info = Level ? LaneName(bCart ? R.CartLane : R.DrillLane) : TEXT("Nejdřív ho kup");
			Out.Button = TEXT("Změnit chodbu");
			Out.Action = 124+i;
			return true;
		}
		const bool bOff = bCart ? R.bCartParked : R.bDrillPaused;
		Out.Name = bCart ? TEXT("Provoz vozíku") : TEXT("Provoz vrtáku");
		Out.Info = !Level ? TEXT("Nejdřív ho kup") : bOff ? TEXT("Stojí") : TEXT("Pracuje");
		Out.Button = bOff ? TEXT("Spustit") : TEXT("Zastavit");
		Out.Action = bCart ? 16 : 8;
		return true;
	}
	case 8: // buildings
	{
		if (i >= Kop::NumBuilds) return false;
		const TCHAR* Names[] = { TEXT("Generátor"), TEXT("Pásy"), TEXT("Větrání"), TEXT("Třídička"), TEXT("Nabíječka robotů"), TEXT("Průzkum") };
		const TCHAR* Effects[] = { TEXT("+3 energie pro stavby, +12 W pro armádu robotů"), TEXT("Dopravník v další chodbě: rovně, vlevo, vpravo"),
			TEXT("Kopete o 12 % rychleji a roboti se méně hřejí"), TEXT("Všechno vykopané má o 25 % vyšší cenu"), TEXT("Vrták i vozík jsou o 25 % rychlejší"), TEXT("Zlato má ještě vyšší cenu") };
		const int Need = FMountainRun::EnergyFor(i);
		Out.Name = FString::Printf(TEXT("%s    %d / 3"),Names[i],R.Builds[i]);
		Out.Info = Need ? FString::Printf(TEXT("%s   (energie %d)"),Effects[i],Need) : FString(Effects[i]);
		Out.Action = 130+i;
		Out.Tint = i ? Mint : FLinearColor(1,.65f,.14f);
		Buy(R.BuildCash(i),R.BuildSteel(i),R.BuildParts(i),R.Builds[i] ? TEXT("Vylepšit") : TEXT("Postavit"));
		if (R.BuildCash(i) && R.EnergyUsed()+Need > R.EnergyMax()) { Out.bOk = false; Out.Button = TEXT("Málo energie"); }
		return true;
	}
	case 9: // talents
	{
		if (i > 5) return false;
		const TCHAR* Names[] = { TEXT("Síla rukou"), TEXT("Rytmus kopání"), TEXT("Větší batoh"), TEXT("Rychlý krok"), TEXT("Motor vrtáku"), TEXT("Korba vozíku") };
		const TCHAR* Effects[] = { TEXT("+10 % k síle nástroje"), TEXT("+5 % k rychlosti kopání"), TEXT("+2 místa v batohu"), TEXT("+6 % k rychlosti chůze"), TEXT("+12 % k síle vrtáku"), TEXT("+2 místa ve vozíku") };
		const bool bLocked = i%2 && R.Talents[i-1] < 3, bMax = R.Talents[i] >= 10;
		Out = { FString::Printf(TEXT("%s    %d / 10"),Names[i],R.Talents[i]), Effects[i], bMax ? TEXT("Hotovo") : TEXT("1 bod"),
			bMax ? TEXT("Nejvyšší stupeň") : bLocked ? FString::Printf(TEXT("Nejdřív č. %d na 3"),i) : FString(R.Points ? TEXT("Vylepšit") : TEXT("Chybí bod")),
			10+i, !bMax && !bLocked && R.Points > 0, Mint };
		return true;
	}
	}
	return false;
}

void AKopHUD::DrawToasts(float Y)
{
	for (FToast& T : Toasts) T.T += GetWorld()->GetDeltaSeconds();
	Toasts.RemoveAll([](const FToast& T){ return T.T>3; });
	for (int i=0; i<2 && i<Toasts.Num(); ++i)
	{
		const FToast& Note = Toasts[Toasts.Num()-1-i];
		Text(Note.Msg,Canvas->SizeX*.5f,Y-32*i*U,22,Note.Tone==2 ? FLinearColor(1,.65f,.14f) : FLinearColor(.24f,1,.84f),.5f);
	}
}

void AKopHUD::DrawHUD()
{
	Super::DrawHUD();
	AKopPC* PC = Cast<AKopPC>(GetOwningPlayerController());
	AKopChar* C = PC ? PC->Ch() : nullptr;
	const AKopState* G = AKopState::Get(this);
	if (!Canvas || !PC || PC->MenuKind == 2 || PC->MenuKind == 3 || !C || !G || C->ColorIx < 0) return;
	const float W = Canvas->SizeX, H = Canvas->SizeY, Mid = W*.5f;
	U = FMath::Min(H/960.f,W/1350.f);
	const FLinearColor Ink(.008f,.013f,.02f,.8f), Gold(1,.65f,.14f), Mint(.24f,1,.84f), White(.98f,.95f,.89f), Dim(.65f,.7f,.73f), Track(.13f,.16f,.19f);
	const int Side = C->Side;
	const FLinearColor East(.34f,.76f,1), West(1.f,.32f,.11f);
	const AMountainSide* Mine = G->LaneFor(Side);
	if (!Mine) return;
	const FMountainRun& R = Mine->Run;
	if (G->Locked())
	{
		Panel(Mid-400*U,H*.5f-112*U,800*U,224*U,Ink);
		Text(Side ? TEXT("ZÁPAD   /   ORANŽOVÁ ZÁKLADNA") : TEXT("VÝCHOD   /   MODRÁ ZÁKLADNA"),Mid,H*.5f-88*U,23,Side ? West : East,.5f);
		Text(G->StartIn < 0 ? FString(TEXT("Čekáme na oba hráče")) : FString::FromInt(G->StartIn),Mid,H*.5f-40*U,42,White,.5f);
		Text(G->StartIn < 0 ? TEXT("[Esc]  Kód pro kámoše") : TEXT("Prokopej se rovně ven a jako první vyběhni na světlo!"),Mid,H*.5f+52*U,21,Mint,.5f);
		return;
	}
	if (PC->bFleet)
	{
		for (FToast& T : Toasts) T.T += GetWorld()->GetDeltaSeconds();
		Toasts.RemoveAll([](const FToast& T){ return T.T>3; });
		DrawFleet(R,PC);
		return;
	}
	if (PC->MenuKind) { DrawToasts(H-46*U); return; } // the window itself shows the rest
	// Each team's simulation runs towards local +X. Project only world positions.
	const FVector P = Mountain::WorldPoint(C->GetActorLocation(),Side);
	int64 Load;
	const int Bag = R.Bag(C->ColorIx,&Load), Loose = R.Bag(-1), Cargo = R.Bag(Mountain::HaulerId), Station = C->Station();
	const bool Full = Loose >= Mountain::GroundLimit || R.Dirt.Num() >= Mountain::MaxLoose;
	const bool CanDig = C->CanDig(R), OnGold = CanDig && R.HasVein() && C->AimingAtVein(R);
	const bool First = !R.Escapes && !R.Levels[0] && !R.Outside();
	FVector Hit;
	int Lane = 0;
	const bool OnFace = C->AimFace(R,Hit,Lane);
	const bool Gate = OnFace && R.AtGate(Lane);

	// Left: the way out and one current goal.
	const FMountainSeam* Seam = nullptr;
	int64 Previous = 0;
	for (const FMountainSeam& S : Mountain::Seams)
	{
		if (R.Dug < S.Threshold) { Seam = &S; break; }
		Previous = S.Threshold;
	}
	FString Goal;
	if (R.Outside()) Goal = TEXT("Cesta ven je volná");
	else if (First) Goal = TEXT("Prodej 4 hroudy a kup v dílně krumpáč");
	else if (R.Blocked(0))
		{
			const TCHAR* Step = R.Mode == 1 && (R.Job == 1 || R.CanMake(1)) ? TEXT("počkej, pec ji taví") : R.CanMake(1) ? TEXT("zapni v peci tavení oceli") :
				R.Stock[0] < 2 ? TEXT("přines do pece železo zleva") : TEXT("přines do pece uhlí zprava");
			Goal = R.Stock[3] >= R.BraceCost(0) ? FString(TEXT("Postav výztuž: jdi ke stěně a stiskni [V]")) : FString::Printf(TEXT("Ocel %d / %d: %s"),R.Stock[3],R.BraceCost(0),Step);
		}
	else Goal = Seam ? FString::Printf(TEXT("Prokopej se k další vrstvě: %s"),Seam->Name) : FString(TEXT("Prokopej se ven"));
	Panel(22*U,22*U,400*U,96*U,Ink);
	Text(FString::Printf(TEXT("Hora %d"),R.Escapes+1),40*U,32*U,20,Gold);
	Text(FString::Printf(TEXT("%.1f m z %.0f m"),Mountain::Metres(R.Dug),Mountain::Metres(Mountain::Goal)).Replace(TEXT("."),TEXT(",")),404*U,32*U,20,White,1);
	Text(Goal,40*U,64*U,18,R.Blocked(0) ? Gold : White);
	const int64 NextStop = Seam ? Seam->Threshold : Mountain::Goal;
	Panel(40*U,98*U,364*U,5*U,Track);
	if (R.Dug > Previous) Panel(40*U,98*U,364*U*FMath::Min(1.f,float(double(R.Dug-Previous)/FMath::Max<int64>(1,NextStop-Previous))),5*U,Seam ? Seam->Tint : Gold);

	// Right: money, bag and the shared store.
	Panel(W-342*U,22*U,320*U,96*U,Ink);
	Text(Kop::Num(R.Cash) + TEXT(" Kč"),W-40*U,30*U,28,Mint,1);
	Text(TEXT("Batoh"),W-324*U,78*U,19,Dim);
	Text(FString::Printf(TEXT("%d / %d"),Bag,R.Capacity()),W-40*U,78*U,19,Bag >= R.Capacity() ? Gold : White,1);
	int Any = 0;
	for (int32 S : R.Stock) Any += S;
	if (Any || R.Side[0] || R.Side[1])
	{
		const TCHAR* Names[] = { TEXT("Železo"), TEXT("Uhlí"), TEXT("Krystaly"), TEXT("Ocel"), TEXT("Součástky") };
		const FLinearColor Cols[] = { {.7f,.3f,.12f}, {.12f,.13f,.16f}, {.3f,.65f,1.f}, {.62f,.68f,.74f}, {.24f,1,.84f} };
		Panel(W-342*U,126*U,320*U,(16+27*5)*U,Ink);
		for (int i=0; i<5; ++i)
		{
			const float Y = (135+27*i)*U;
			Panel(W-324*U,Y+5*U,13*U,13*U,Cols[i]);
			Text(Names[i],W-300*U,Y,18,Dim);
			Text(FString::FromInt(R.Stock[i]),W-40*U,Y,18,R.Stock[i] ? White : Dim,1);
		}
	}

	// Middle: level and order.
	Panel(Mid-190*U,22*U,380*U,(R.HasOrder() ? 74 : 44)*U,Ink);
	Text(FString::Printf(TEXT("Úroveň %d"),R.Rank),Mid-172*U,31*U,18,Mint);
	Text(R.Points ? FString::Printf(TEXT("[T]  Volné body: %d"),R.Points) : FString(TEXT("[T]  Talenty")),Mid+172*U,31*U,18,R.Points ? Gold : Dim,1);
	if (R.HasOrder())
	{
		Text(FString::Printf(TEXT("Zakázka: %s"),*R.OrderName()),Mid-172*U,61*U,18,White);
		Text(FString::Printf(TEXT("%d / %d"),R.OrderProgress,R.OrderGoal()),Mid+172*U,61*U,18,Gold,1);
	}

	// Robots: only what they are doing.
	float BotY = 126*U;
	auto BotLine = [&](const FString& Name, const TCHAR* State, FLinearColor Col)
	{
		Panel(22*U,BotY,400*U,32*U,Ink);
		Text(Name,40*U,BotY+5*U,17,Dim);
		Text(State,404*U,BotY+5*U,17,Col,1);
		BotY += 34*U;
	};
	if (R.Drill) BotLine(FString::Printf(TEXT("Vrták, %s"),LaneName(R.DrillLane)),R.bDrillPaused ? TEXT("stojí  [R]") : R.Blocked(R.DrillLane) ? TEXT("čeká na výztuž") : Mine->bAugerRunning ? TEXT("kope") : TEXT("čeká na odvoz"),R.bDrillPaused || !Mine->bAugerRunning ? Gold : Mint);
	if (R.Cart) BotLine(FString::Printf(TEXT("Vozík, %s"),LaneName(R.CartLane)),R.bCartParked ? TEXT("zaparkovaný  [H]") : Mine->bReturning ? TEXT("veze náklad") : *FString::Printf(TEXT("%d / %d"),Cargo,R.CartCapacity()),R.bCartParked ? Gold : Mint);
	if (R.Mode) BotLine(R.Mode == 1 ? TEXT("Pec, ocel") : TEXT("Pec, součástky"),R.Job ? TEXT("pracuje") : TEXT("chybí suroviny"),R.Job ? Mint : Gold);
	const FRobotFleet& Fleet = R.Fleet;
	const bool Hot = Fleet.Heat > 70.f, Shortage = Fleet.Demand() > Fleet.Supply();
	const FString FleetNow = !Fleet.Total() ? TEXT("koupit první roboty") : R.Blocked(R.FleetLane) && Fleet.Active(0) ? TEXT("čeká na výztuž") : Hot ? TEXT("přehřátí") : Shortage ? TEXT("chybí proud") :
		Fleet.Boost > 0 ? FString::Printf(TEXT("turbo %d s"),FMath::CeilToInt(Fleet.Boost)) : FString::Printf(TEXT("výkon %.0f %%"),100.f*Fleet.Efficiency());
	BotLine(Fleet.Total() ? FString::Printf(TEXT("[B]  Armáda robotů  %d"),Fleet.Total()) : FString(TEXT("[B]  Armáda robotů")),*FleetNow,Hot || Shortage || R.Blocked(R.FleetLane) ? Gold : Mint);

	if (G->bRace)
	{
		const FMountainRun& Rival = G->Other(Side);
		const float Y = (R.HasOrder() ? 104 : 74)*U;
		Panel(Mid-190*U,Y,380*U,68*U,Ink);
		Text(FString::Printf(TEXT("Soupeř  %.1f m"),Mountain::Metres(Rival.Dug)).Replace(TEXT("."),TEXT(",")),Mid-172*U,Y+8*U,18,Side ? East : West);
		const TCHAR* Standing = G->Winner >= 0 ? (G->Winner == Side ? TEXT("Vyhráls!") : TEXT("Vyhrál soupeř")) :
			R.Dug == Rival.Dug ? TEXT("Vyrovnáno") : R.Dug > Rival.Dug ? TEXT("Vedeš") : TEXT("Vede soupeř");
		Text(Standing,Mid+172*U,Y+8*U,18,(G->Winner >= 0 ? G->Winner == Side : R.Dug >= Rival.Dug) ? Mint : Gold,1);
		Text(G->Votes ? FString(TEXT("Hlasuje se o novém závodě")) : FString::Printf(TEXT("Jeho roboti  %d"),Rival.Fleet.Total()),Mid-172*U,Y+37*U,17,G->Votes ? Gold : Dim);
		Text(FString::Printf(TEXT("%02d:%02d:%02d"),G->RaceSeconds/3600,(G->RaceSeconds/60)%60,G->RaceSeconds%60),Mid+172*U,Y+37*U,17,Dim,1);
	}

	// Signs in the world.
	auto Marker = [&](FVector Target, const FString& Name, FLinearColor Col, float Range)
	{
		FVector2D S;
		if (FVector::Dist2D(P,Target) < Range && PC->ProjectWorldLocationToScreen(Mountain::WorldPoint(Target,Side),S) && S.Y > 60*U && S.Y < H-140*U && S.X > 90*U && S.X < W-90*U)
			Text(Name,S.X,S.Y,19,Col,.5f);
	};
	const TCHAR* Places[] = { TEXT("VÝKUP"), TEXT("PEC"), TEXT("DÍLNA"), TEXT("ROBOTI"), TEXT("STAVBY") };
	for (int i=0; i<5; ++i) if (Station != i+1) Marker(Kop::Stations[i]+FVector(0,0,185),Places[i],i == 0 ? Gold : Mint,1500);
	if (FMountainRun::LaneOf(P) == -1)
	{
		Marker(FVector(345,0,262),TEXT("VEN"),White,1700);
		Marker(FVector(60,-300,262),TEXT("ŽELEZO"),FLinearColor(1.f,.5f,.25f),1700);
		Marker(FVector(60,300,262),TEXT("UHLÍ"),FLinearColor(.45f,.7f,1.f),1700);
	}

	const float CY = H*.5f;
	Panel(Mid-5*U,CY-5*U,10*U,10*U,Ink);
	Panel(Mid-3*U,CY-3*U,6*U,6*U,OnGold ? Gold : CanDig ? Mint : White);
	if (OnGold) Text(FString::Printf(TEXT("×%d"),3+R.Builds[5]),Mid,CY+18*U,19,Gold,.5f);

	const int Nearby = R.Nearest(P);
	int Raw = 0;
	for (const FMountainClod& D : R.Dirt) if (D.Carrier == C->ColorIx && D.Kind) ++Raw;
	if (!OnGold && R.HasVein() && !Full)
	{
		FVector2D Vein;
		if (FVector::Dist2D(P,R.VeinCenter()) < 1200 && PC->ProjectWorldLocationToScreen(Mountain::WorldPoint(R.VeinCenter(),Side),Vein) &&
			Vein.X>36*U && Vein.X<W-36*U && Vein.Y>180*U && Vein.Y<H-150*U)
			for (int Sign : {-1,1}) Panel(Vein.X+(Sign*16-1.5f)*U,Vein.Y-7*U,3*U,14*U,Gold);
	}
	if (R.Outside() && P.X < Mountain::Exit) Marker(FVector(Mountain::Exit,0,234),TEXT("CÍL"),Gold,9000);
	for (TActorIterator<AKopChar> It(GetWorld()); It; ++It)
	{
		const APlayerState* PS = It->GetPlayerState();
		if (*It != C && It->ColorIx >= 0 && PS) Marker(Mountain::WorldPoint(It->GetActorLocation(),Side)+FVector(0,0,118),PS->GetPlayerName().Left(16),It->Side ? West : East,2250);
	}
	FString Hint;
	FLinearColor HintColor = White;
	if (Station)
	{
		const TCHAR* Open[] = { TEXT("[E]   Otevřít výkup"), TEXT("[E]   Otevřít pec"), TEXT("[E]   Otevřít dílnu"), TEXT("[E]   Otevřít roboty"), TEXT("[E]   Otevřít stavby") };
		Hint = Station == 1 && Bag ? FString::Printf(TEXT("[E]   Prodat batoh za %s Kč%s"),*Kop::Num(Load),Raw ? TEXT(", i se surovinami") : TEXT("")) :
			Station == 2 && Raw ? FString::Printf(TEXT("[E]   Dát suroviny do pece: %d"),Raw) : FString(Open[Station-1]);
	}
	else if (Gate && R.Stock[3] >= R.BraceCost(Lane))
	{
		Hint = FString::Printf(TEXT("[V]   Postavit výztuž za %d oceli"),R.BraceCost(Lane));
		HintColor = Gold;
	}
	else if (Bag >= R.Capacity()) Hint = Raw ? TEXT("Plný batoh. Suroviny dej do pece, zbytek prodej u výkupu.") : TEXT("Plný batoh. Vrať se do základny k výkupu.");
	else if (Nearby >= 0)
	{
		const FMountainClod& D = R.Dirt[Nearby];
		Hint = FString::Printf(TEXT("[E]   Sebrat %s   •   %s Kč"),D.bGold ? TEXT("zlato") : D.Kind == 1 ? TEXT("železo") : D.Kind == 2 ? TEXT("uhlí") : D.Kind == 3 ? TEXT("krystal") : TEXT("hlínu"),*Kop::Num(D.Value));
		if (D.bGold) HintColor = Gold;
	}
	else if (Gate)
	{
		Hint = FString::Printf(TEXT("%s Výztuž: ocel %d / %d"),Lane == 2 && !R.Braces[2] ? TEXT("Za výztuží jsou krystaly.") : Lane ? TEXT("Hlouběji je bohatší skála.") : TEXT("Dál to bez výztuže spadne."),R.Stock[3],R.BraceCost(Lane));
		HintColor = Gold;
	}
	else if (R.Outside())
	{
		bool InTransit = false;
		for (const FFleetRoute& Route : Fleet.Routes) InTransit |= Route.Load > 0;
		Hint = P.X < Mountain::Exit ? (G->bRace && G->Winner < 0 ? TEXT("Utíkej na světlo! Vyhraje, kdo je první venku.") : TEXT("Průchod je otevřený. Vyjdi na světlo!")) :
			G->bRace ? TEXT("Nový závod navrhneš klávesou [N] u výkupu.") :
			R.Dirt.Num() ? TEXT("Nejdřív prodejte, co zbylo na zemi a v batozích.") : InTransit ? TEXT("Počkej, až roboti vyloží náklad.") :
			TEXT("[N]   Další hora: začneš znovu, talenty zůstanou a síla bude o 25 % vyšší.");
	}
	else if (Full) Hint = TEXT("Na zemi už není místo. Odnes něco do základny.");
	else if (First && CanDig) Hint = TEXT("Drž levé tlačítko myši a kopej.");
	else if (First && Bag) Hint = TEXT("Otoč se a dojdi k výkupu v základně.");
	else if (First) Hint = R.Cash >= Mountain::Price(0,0) ? TEXT("Dojdi do dílny a kup krumpáč.") : TEXT("Dojdi ke stěně před sebou.");
	if (!Hint.IsEmpty())
	{
		const float Width = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Hint,HudFont(22*U*.75f,true)).X+56*U;
		Panel(Mid-Width*.5f,H-96*U,Width,54*U,Ink);
		Text(Hint,Mid,H-83*U,22,HintColor,.5f);
	}
	DrawToasts(H-140*U);
}
using namespace Ui;

TSharedRef<SWidget> AKopPC::MainMenu()
{
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	TWeakObjectPtr<UKopGameInstance> W = GI;
	const bool bSteam = GI->SteamReady(), bFac = UKopGameInstance::HasFactory(false), bSolo = UKopGameInstance::HasFactory(true), bDuel = UKopGameInstance::HasSave(true), bDig = UKopGameInstance::HasSave();
	auto Pict = [](int32 Id, float Size) -> TSharedRef<SWidget> { return SNew(SBox).WidthOverride(Size).HeightOverride(Size)[SNew(SImage).Image(Pic::Brush(Id,Size))]; };
	auto Go = [](const FString& S, const FString& Info, TFunction<void()> Fn, bool bMain) -> TSharedRef<SWidget>
	{
		return SNew(SButton).ButtonStyle(&Btn(bMain)).HAlign(HAlign_Fill).ContentPadding(FMargin(20,13)).OnClicked_Lambda([Fn] { Fn(); return FReply::Handled(); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(S)).Font(Face(bMain ? 22 : 17)).ColorAndOpacity(bMain ? CInk : CWhite)]
			+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(Info)).Font(Face(14,"Regular")).ColorAndOpacity(bMain ? CInk : CDim)]
		];
	};
	// Left: play. The factory race comes first.
	TSharedRef<SVerticalBox> L = SNew(SVerticalBox);
	L->AddSlot().AutoHeight().Padding(0,0,0,10)[Go(bFac ? TEXT("Pokračovat v továrně 1 na 1") : TEXT("Založit továrnu 1 na 1"),bFac ? TEXT("Vaše rozehraná hra čeká") : TEXT("Ty hostuješ, kámoš se připojí kódem"),[W,bFac] { if (W.IsValid()) W->HostFactory(bFac,false); },true)];
	if (bFac) L->AddSlot().AutoHeight().Padding(0,0,0,10)[Go(TEXT("Nová továrna 1 na 1"),TEXT("Přepíše tu rozehranou"),[W] { if (W.IsValid()) W->HostFactory(false,false); },false)];
	L->AddSlot().AutoHeight().Padding(0,0,0,26)[Go(bSolo ? TEXT("Pokračovat sám") : TEXT("Zkusit továrnu sám"),bSolo ? TEXT("Tvoje továrna bez soupeře") : TEXT("Bez soupeře, na naučení"),[W,bSolo] { if (W.IsValid()) W->HostFactory(bSolo,true); },false)];
	L->AddSlot().AutoHeight().Padding(0,0,0,6)[Txt(TEXT("Starší hry s krumpáčem"),14,CDim,false)];
	TSharedRef<SVerticalBox> Old = SNew(SVerticalBox);
	auto Small = [&](const TCHAR* S, TFunction<void()> Fn) { Old->AddSlot().AutoHeight().Padding(0,0,0,6)[Button(S,MoveTemp(Fn),false,14)]; };
	Small(bDuel ? TEXT("Pokračovat v závodě 1 na 1") : TEXT("Závod 1 na 1"),[W,bDuel] { if (W.IsValid()) W->Host(bDuel,true); });
	if (bDuel) Small(TEXT("Nový závod 1 na 1 (starý přepíše)"),[W] { if (W.IsValid()) W->Host(false,true); });
	Small(bDig ? TEXT("Pokračovat ve společném kopání") : TEXT("Kopat spolu"),[W,bDig] { if (W.IsValid()) W->Host(bDig); });
	if (bDig) Small(TEXT("Nové společné kopání (staré přepíše)"),[W] { if (W.IsValid()) W->Host(false); });
	L->AddSlot().AutoHeight()[Old];

	// Right: who I am and how to meet.
	TSharedRef<SVerticalBox> R = SNew(SVerticalBox);
	if (!GI->NetError.IsEmpty()) R->AddSlot().AutoHeight().Padding(0,0,0,14)[Txt(GI->NetError,14,CRed)];
	R->AddSlot().AutoHeight()[Txt(TEXT("Připojit se ke kámošovi"),19,CWhite)];
	R->AddSlot().AutoHeight().Padding(0,8,0,22)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1).Padding(0,0,8,0)[SNew(SEditableTextBox).Font(EditFont()).Padding(FMargin(10,8)).HintText(FText::FromString(TEXT("jeho kód, např. ABCD-EFG"))).Text(FText::FromString(GI->LastIP)).OnTextChanged_Lambda([W](const FText& T) { if (W.IsValid()) W->LastIP = T.ToString(); })]
		+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Připojit"),[W] { if (W.IsValid() && !W->LastIP.TrimStartAndEnd().IsEmpty()) W->Join(W->LastIP); },true)]
	];
	if (bSteam)
	{
		R->AddSlot().AutoHeight()[Txt(TEXT("Tvůj kód pro kámoše, platí pořád"),14,CDim,false)];
		R->AddSlot().AutoHeight().Padding(0,4,0,10)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).Padding(0,0,8,0)[SNew(SBorder).BorderImage(Paper()).Padding(FMargin(14,4)).VAlign(VAlign_Center)[Txt(GI->MyCode(),26,CInk)]]
			+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Zkopírovat"),[W] { if (W.IsValid()) FPlatformApplicationMisc::ClipboardCopy(*W->MyCode()); })]
		];
		R->AddSlot().AutoHeight().Padding(0,0,0,22)
		[
			SNew(SButton).ButtonStyle(&Btn(false)).HAlign(HAlign_Center).ContentPadding(FMargin(12,7)).OnClicked_Lambda([W] { if (W.IsValid()) W->bLan = !W->bLan; return FReply::Handled(); })
			[SNew(STextBlock).Font(Face(13,"Regular")).ColorAndOpacity(CWhite).Text_Lambda([W] { return FText::FromString(W.IsValid() && W->bLan ? TEXT("Hostuju jen na stejné Wi-Fi, přes IP adresu (změnit)") : TEXT("Hostuju odkudkoli, přes kód (změnit)")); })]
		];
	}
	else R->AddSlot().AutoHeight().Padding(0,0,0,22)[Txt(TEXT("Steam neběží. Zapni ho, přihlas se a spusť hru znovu, pak dostaneš kód, přes který se kámoš připojí odkudkoli. Bez Steamu to jde jen na stejné Wi-Fi."),14,CGold,false)];
	R->AddSlot().AutoHeight()[Txt(TEXT("Tvoje jméno"),14,CDim,false)];
	R->AddSlot().AutoHeight().Padding(0,4,0,22)[SNew(SEditableTextBox).Font(EditFont()).Padding(FMargin(10,8)).Text(FText::FromString(GI->PlayerName)).OnTextChanged_Lambda([W](const FText& T) { if (W.IsValid()) W->PlayerName = T.ToString(); })];
	R->AddSlot().AutoHeight()[Button(TEXT("Konec"),[this] { UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false); })];

	// Above: the name of the game over a shelf with what it is about.
	TSharedRef<SHorizontalBox> Shelf = SNew(SHorizontalBox);
	for (int32 Id : { Pic::Of(Factory::Extractor), Pic::Of(Factory::Furnace), Pic::Of(Factory::Assembler), Pic::Bot(Factory::Carry), int32(Pic::Cutter) }) Shelf->AddSlot().AutoWidth()[Pict(Id,104)];
	return SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(1180)[SNew(SBorder).BorderImage(Card()).Padding(FMargin(38,28))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0,0,0,24)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(TEXT("Kopeme, kámo!"))).Font(Face(50,"Black")).ColorAndOpacity(CGold)]
				+ SVerticalBox::Slot().AutoHeight()[Txt(TEXT("Postav továrnu, zaměstnej roboty a buď venku z hory první."),16,CDim,false)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBorder).BorderImage(Well()).Padding(FMargin(10,4))[Shelf]]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).Padding(0,0,34,0)[L]
			+ SHorizontalBox::Slot().FillWidth(1)[SNew(SBorder).BorderImage(Row()).Padding(FMargin(24,20))[R]]
		]
	]]];
}
TSharedRef<SWidget> AKopPC::PauseMenu()
{
	const AKopState* G = AKopState::Get(this);
	const bool Race = G && G->bRace;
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
	if (Race && G->BestSeconds)
		V->AddSlot().AutoHeight()[Txt(FString::Printf(TEXT("Východ %d   /   Západ %d     •     Rekord   %02d:%02d:%02d"),
			G->EastWins,G->WestWins,G->BestSeconds/3600,(G->BestSeconds/60)%60,G->BestSeconds%60),16,CGold)];
	V->AddSlot().AutoHeight()[Txt(TEXT("Ovládání"), 14, CGold)];
	V->AddSlot().AutoHeight().Padding(0,4,0,16)[Txt(
		TEXT("WASD   pohyb     /     mezerník   skok     /     levé tlačítko   kopání\n")
		TEXT("E   sebrat, prodat batoh nebo otevřít místo, u kterého stojíš\n")
		TEXT("B   armáda robotů     /     V   postavit výztuž u stěny     /     T   talenty\n")
		TEXT("R   vrták     /     H   zaparkovat vozík     /     F   poslat ho s nákladem\n\n")
		TEXT("Rovně se kope ven, vlevo je železo a vpravo uhlí.\n")
		TEXT("Pec udělá ze železa a uhlí ocel. Bez ocelových výztuží se rovně nedostaneš.\n")
		TEXT("První výztuž vpravo odkryje krystaly. S ocelí z nich jsou součástky na vrták, vozík a stavby.\n")
		TEXT("Za každou prodanou hroudu máš šroub. Ze šroubů a peněz stavíš armádu robotů."), 14, CWhite, false)];
	if (Race) V->AddSlot().AutoHeight().Padding(0,0,0,14)[Txt(TEXT("Závod: každý má svou základnu, peníze i roboty. Vyhraje, kdo první vyběhne rovnou chodbou ven. Nový závod musí u výkupu potvrdit oba."),13,CGold,false)];
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Button(TEXT("Zpátky do práce"), [this] { CloseMenu(); }, true)];
	V->AddSlot().AutoHeight()[Button(HasAuthority() ? TEXT("Uložit a odejít do menu") : TEXT("Odpojit se"), [this] { Leave(); })];
	return SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(700)[SNew(SBorder).BorderImage(Card()).Padding(FMargin(32, 26))[V]]];
}

TSharedRef<SWidget> AKopPC::StationMenu(int32 Kind)
{
	const TCHAR* Titles[] = { TEXT("Výkup"), TEXT("Pec"), TEXT("Dílna"), TEXT("Roboti"), TEXT("Stavby"), TEXT("Talenty") };
	const TCHAR* Notes[] = { TEXT("Tady se jen prodává. Vylepšení koupíš v dílně."), TEXT("Suroviny přines v batohu, nebo je nech přivézt."), TEXT("Lepší výbava pro celou partu."),
		TEXT("Vrták a vozík. Velkou armádu robotů řídíš odkudkoli klávesou B."), TEXT("Energie nestačí na všechno. Vyberte si, co se vám hodí."), TEXT("Body dostáváš za úrovně a zůstanou ti i v další hoře.") };
	TWeakObjectPtr<AKopPC> Me = this;
	auto Row = [Me,Kind](int i)
	{
		FStationRow Q;
		const AKopState* G = Me.IsValid() ? AKopState::Get(Me.Get()) : nullptr;
		if (!G || !Me->Ch()) return Q;
		const int32 Side = Me->Ch()->Side;
		int64 Load;
		const int Bag = G->ForSide(Side).Bag(Me->Ch()->ColorIx,&Load);
		StationRow(G,Side,Bag,Load,Kind,i,Q);
		return Q;
	};
	auto Live = [](TFunction<FString()> F, int32 Size, TFunction<FLinearColor()> Col, bool bBold = true, bool bWrap = false)
	{
		return SNew(STextBlock).Text_Lambda([F] { return FText::FromString(F()); }).Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular",Size))
			.AutoWrapText(bWrap).ColorAndOpacity_Lambda([Col] { return FSlateColor(Col()); });
	};
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Txt(Titles[Kind-4],30,CGold)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,22,0)
		[
			Live([Me,Kind]
			{
				const AKopState* G = Me.IsValid() ? AKopState::Get(Me.Get()) : nullptr;
				if (!G || !Me->Ch()) return FString();
				return Kind == 9 ? FString::Printf(TEXT("Volné body: %d"),G->ForSide(Me->Ch()->Side).Points) : Kop::Num(G->ForSide(Me->Ch()->Side).Cash) + TEXT(" Kč");
			},24,[] { return FLinearColor(.24f,1,.84f); })
		]
		+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Zavřít  [E]"),[Me] { if (Me.IsValid()) Me->CloseMenu(); },false,13)]
	];
	V->AddSlot().AutoHeight().Padding(0,2,0,Kind == 9 ? 14 : 4)[Txt(Notes[Kind-4],13,CDim,false)];
	if (Kind != 9) V->AddSlot().AutoHeight().Padding(0,0,0,14)
	[
		Live([Me,Kind]
		{
			const AKopState* G = Me.IsValid() ? AKopState::Get(Me.Get()) : nullptr;
			if (!G || !Me->Ch()) return FString();
			const FMountainRun& R = G->ForSide(Me->Ch()->Side);
			FString S = FString::Printf(TEXT("Ve skladu:   železo %d     uhlí %d     krystaly %d     ocel %d     součástky %d"),R.Stock[0],R.Stock[1],R.Stock[2],R.Stock[3],R.Stock[4]);
			if (Kind == 8) S += FString::Printf(TEXT("\nEnergie:   použito %d z %d"),R.EnergyUsed(),R.EnergyMax());
			return S;
		},14,[] { return CWhite; })
	];
	for (int i=0; i<6; ++i)
	{
		const FStationRow Start = Row(i);
		if (Start.Name.IsEmpty()) break;
		V->AddSlot().AutoHeight().Padding(0,0,0,7)
		[
			SNew(SBorder).BorderImage(Ui::Row()).Padding(FMargin(14,9))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,16,0)[Txt(FString::FromInt(i+1),24,Start.Tint)]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Live([Row,i] { return Row(i).Name; },17,[] { return CWhite; })]
					+ SVerticalBox::Slot().AutoHeight()[Live([Row,i] { return Row(i).Info; },12,[] { return CDim; },false,true)]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12,0,14,0)[Live([Row,i] { return Row(i).Price; },14,[Row,i] { return Row(i).bOk ? CGold : CDim; })]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(196)
					[
						SNew(SButton).IsFocusable(false).ButtonStyle(&Btn(true)).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(8,9))
						.IsEnabled_Lambda([Row,i] { return Row(i).bOk; })
						.OnClicked_Lambda([Me,i] { if (Me.IsValid()) Me->PressRow(i); return FReply::Handled(); })
						[Live([Row,i] { return Row(i).Button; },13,[Row,i] { return Row(i).bOk ? CWhite : CDim; })]
					]
				]
			]
		];
	}
	V->AddSlot().AutoHeight().Padding(0,6,0,0)[Txt(TEXT("Klikni na tlačítko, nebo zmáčkni číslo řádku."),12,CDim,false)];
	static const FSlateColorBrush Shade(FLinearColor(0,0,0,.45f));
	return SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SBorder).BorderImage(&Shade)]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(920)[SNew(SBorder).BorderImage(Card()).Padding(FMargin(28,22))[V]]];
}

void AKopPC::PressRow(int32 i)
{
	const AKopState* G = AKopState::Get(this);
	AKopChar* C = Ch();
	if (!G || !C || MenuKind < 4) return;
	int64 Load;
	const int Bag = G->ForSide(C->Side).Bag(C->ColorIx,&Load);
	FStationRow Q;
	if (StationRow(G,C->Side,Bag,Load,MenuKind,i,Q)) C->ServerUse(Q.Action);
}

// E does the obvious thing first: empty the bag, otherwise open the window.
void AKopPC::PressUse()
{
	const AKopState* G = AKopState::Get(this);
	AKopChar* C = Ch();
	if (!G || !C) return;
	if (MenuKind >= 4) { CloseMenu(); return; }
	if (MenuKind) return;
	const int Station = C->Station();
	bool bRaw = false;
	for (const FMountainClod& D : G->ForSide(C->Side).Dirt) bRaw |= D.Carrier == C->ColorIx && D.Kind && G->ForSide(C->Side).Stock[D.Kind-1] < 999;
	if (!Station || (Station == 1 && G->ForSide(C->Side).Bag(C->ColorIx)) || (Station == 2 && bRaw)) C->ServerUse(0);
	else OpenMenu(3+Station);
}
// ------------------------------------------------------------------ ovladani

AKopPC::AKopPC() { bAutoManageActiveCameraTarget = true; }

TSharedRef<SWidget> AKopPC::BuildMenu(int32 Kind) { return Kind == 2 ? PauseMenu() : Kind >= 4 ? StationMenu(Kind) : MainMenu(); }

void AKopPC::OpenMenu(int32 Kind)
{
	CloseMenu();
	if (!GEngine || !GEngine->GameViewport || !IsLocalController()) return;
	if (AKopChar* C = Ch()) C->bFire = false;
	MenuKind = Kind;
	Menu = BuildMenu(Kind);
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
	else
	{
		CloseMenu();
		if (UKopGameInstance* GI = GetGameInstance<UKopGameInstance>()) GI->NetError.Reset(); // no longer "connecting"
	}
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
	auto On = [this](FKey K, TFunction<void(AKopChar*)> F, EInputEvent E = IE_Pressed, bool bInWindow = false)
	{
		FInputKeyBinding B(FInputChord(K, false, false, false, false), E);
		B.bConsumeInput = false;
		B.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this, F, E, bInWindow] { if (AKopChar* C = Ch()) if (!Menu.IsValid() || E == IE_Released || (bInWindow && MenuKind >= 4)) F(C); });
		InputComponent->KeyBindings.Add(B);
	};
	On(EKeys::LeftMouseButton, [this](AKopChar* C) { C->bFire = !bFleet; });
	On(EKeys::LeftMouseButton, [](AKopChar* C) { C->bFire = false; }, IE_Released);
	On(EKeys::SpaceBar, [this](AKopChar* C) { if (!bFleet) C->Jump(); });
	On(EKeys::SpaceBar, [](AKopChar* C) { C->StopJumping(); }, IE_Released);
	On(EKeys::T, [this](AKopChar* C){ bFleet = false; if (MenuKind == 9) CloseMenu(); else OpenMenu(9); }, IE_Pressed, true);
	On(EKeys::B, [this](AKopChar* C){ if (MenuKind) CloseMenu(); bFleet = !bFleet; C->bFire = false; C->StopJumping(); }, IE_Pressed, true);
	On(EKeys::E, [this](AKopChar* C){ if (bFleet) bFleet = false; else PressUse(); }, IE_Pressed, true);
	On(EKeys::N, [this](AKopChar* C){ if (!bFleet) C->ServerUse(5); }, IE_Pressed, true);
	auto Gameplay = [&](FKey K, int32 Action) { On(K, [this,Action](AKopChar* C){ if (!bFleet) C->ServerUse(Action); }); };
	Gameplay(EKeys::V,128);
	Gameplay(EKeys::R,8);
	Gameplay(EKeys::F,9);
	Gameplay(EKeys::H,16);
	const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight };
	const FKey Pad[] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight };
	// On Czech and Slovak layouts the number row sends accented letters, which are different keys for the engine.
	const uint32 Cz[] = { 43, 283, 353, 269, 345, 382, 253, 225 }, Sk[] = { 43, 318, 353, 269, 357, 382, 253, 225 };
	for (int i=0; i<8; ++i)
	{
		const TSet<FKey> Keys = { Numbers[i], Pad[i], FInputKeyManager::Get().GetKeyFromCodes(0,Cz[i]), FInputKeyManager::Get().GetKeyFromCodes(0,Sk[i]) };
		for (const FKey& Key : Keys) On(Key, [this,i](AKopChar* C) { if (bFleet) FleetRow = i; else PressRow(i); }, IE_Pressed, true);
	}
	On(EKeys::Up, [this](AKopChar*){ if (bFleet) FleetRow = (FleetRow+7)%8; });
	On(EKeys::Down, [this](AKopChar*){ if (bFleet) FleetRow = (FleetRow+1)%8; });
	auto FleetCommand = [&](FKey K, int32 Action, bool bUseSelection = true)
	{
		On(K, [this,Action,bUseSelection](AKopChar* C) { if (bFleet) C->ServerUse(Action + (bUseSelection ? FleetRow : 0)); });
	};
	FleetCommand(EKeys::Enter,20);
	FleetCommand(EKeys::Add,20);
	FleetCommand(EKeys::K,60);
	FleetCommand(EKeys::U,30);
	FleetCommand(EKeys::X,40);
	FleetCommand(EKeys::O,50,false);
	FleetCommand(EKeys::P,51,false);
	FleetCommand(EKeys::L,52,false);
	FInputKeyBinding Esc(FInputChord(EKeys::Escape, false, false, false, false), IE_Pressed);
	Esc.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this] {
		if (MenuKind == 3) return;
		if (bFleet) bFleet = false;
		else if (Menu.IsValid()) CloseMenu();
		else OpenMenu(2);
	});
	InputComponent->KeyBindings.Add(Esc);
}

void AKopPC::Walk(APawn* C)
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

void AKopPC::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	const AKopState* Match = AKopState::Get(this);
	if (!bReadySent && IsLocalController() && Ch() && Ch()->ColorIx >= 0 && Match &&
		Match->East && Match->West && Match->East->Faces.Num() && Match->West->Faces.Num())
	{
		bReadySent = true;
		ServerReadyForRace();
	}
	if (Match && Match->Locked() && Ch())
	{
		bFleet = Ch()->bFire = false;
		if (MenuKind >= 4) CloseMenu();
		return;
	}
	if (MenuKind == 3)
	{
		if (AActor* V = GetViewTarget()) V->SetActorRotation(FRotator(-9 + FMath::Sin(GetWorld()->GetTimeSeconds() * .13f) * 1.5f, 24 + FMath::Sin(GetWorld()->GetTimeSeconds() * .09f) * 9, 0));
	}
	else if (AKopChar* C = Ch())
	{
		if (MenuKind >= 4 && MenuKind <= 8 && C->Station() != MenuKind-3) CloseMenu(); // moved away, e.g. to the next mountain
		if (!Menu.IsValid() && !bFleet)
		{
			Walk(C);
		}
	}
	BotTick(Dt);
}
void AKopPC::ClientToast_Implementation(const FString& Msg, uint8 Tone)
{
	if (AKopHUD* H = Cast<AKopHUD>(GetHUD())) H->Toast(Msg, Tone);
	if (Tone == 2) Kop::Sfx2D(this, TEXT("S_Nope"), .4f);
}
