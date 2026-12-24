#include "Kop.h"
#include "Engine/Canvas.h"

namespace
{
	const TCHAR* const FleetNames[] = {
		TEXT("Horník"), TEXT("Kurýr"), TEXT("Skener"), TEXT("Třídič"),
		TEXT("Mechanik"), TEXT("Generátor"), TEXT("Výrobník dílů"), TEXT("Demoliční robot")
	};
	static_assert(UE_ARRAY_COUNT(FleetNames) == FRobotFleet::RoleCount);

	FString FleetNumber(int64 Value)
	{
		FString Out = FString::Printf(TEXT("%lld"),Value);
		for (int i=Out.Len()-3; i>0; i-=3) Out.InsertAt(i,TEXT(' '));
		return Out;
	}

	FString FleetCost(int64 Cash, int64 Parts)
	{
		return FString::Printf(TEXT("%s Kč   +   %s dílů"),*FleetNumber(Cash),*FleetNumber(Parts));
	}

	FString FleetRate(const FRobotFleet& Fleet, int i)
	{
		if (i==1) return FString::Printf(TEXT("%.1f m/s"),Fleet.CourierSpeed()/100.f).Replace(TEXT("."),TEXT(","));
		if (i==5) return FString::Printf(TEXT("+%.1f W"),Fleet.Rate(i)).Replace(TEXT("."),TEXT(","));
		return FString::Printf(TEXT("%.2f / s"),Fleet.Rate(i)).Replace(TEXT("."),TEXT(","));
	}

	FString FleetAdvice(const FMountainRun& R, int Loose)
	{
		const FRobotFleet& F = R.Fleet;
		if (R.Outside()) return TEXT("Průchod je volný. Kurýři můžou odvézt zbylé hroudy.");
		if (!F.Total()) return TEXT("Za každou prodanou hroudu získáš 1 díl. Začni kurýrem [2] pro odvoz nebo horníkem [1] pro těžbu.");
		if (Loose>=Mountain::GroundLimit-4 || R.Dirt.Num()>=Mountain::MaxLoose-4)
			return TEXT("Dochází místo na hlínu. Posil kurýry [2] nebo posbírej hroudy a prodej náklad u pultu.");
		if (F.Heat>70.f) return F.Total()>=F.Required(4) ?
			TEXT("Přehřátí brzdí výrobu. Posil mechaniky [5] nebo klávesou [X] vypni některý typ robotů.") :
			TEXT("Přehřátí brzdí výrobu. Dočasně vypni horníky [1] klávesou [X].");
		if (F.Demand()>F.Supply()) return F.Total()>=F.Required(5) ?
			TEXT("Odběr převyšuje výrobu. Posil generátory [6] nebo vypni nepotřebné roboty klávesou [X].") :
			TEXT("Málo proudu. Vypni nepotřebné roboty klávesou [X], dokud neodemkneš generátory [6].");
		if (!F.Active(1) && !(R.Cart && !R.bCartParked) && (!R.Crew.Owned[FShiftCrew::Porter] || R.Crew.bStandBy))
			return TEXT("Chybí odvoz. Nasaď kurýry [2], jinak budeš muset nosit hlínu k výkupu v batohu.");
		if (!F.Active(0) && !F.Active(7) && !(R.Drill && !R.bDrillPaused) && (!R.Crew.Owned[FShiftCrew::Miner] || R.Crew.bRest))
			return TEXT("Těžba čeká na tebe. Nasaď horníky [1] nebo kopej sám.");
		if (Loose>Mountain::GroundLimit/2)
			return TEXT("Na zemi se hromadí hlína. Vylepši kurýry [2] klávesou [U] nebo kup další.");
		if (F.Active(2) && !F.Active(0)) return TEXT("Skener připravuje zlato. Zapni horníky [1], aby ho vytěžili.");
		return TEXT("Flotila má dost proudu i chlazení. Vylepšení [U] platí pro všechny roboty vybraného typu.");
	}
}

void AKopHUD::DrawFleet(const FMountainRun& R, AKopPC* PC)
{
	const FRobotFleet& F = R.Fleet;
	const int Row = PC->FleetRow;
	const int Count = F.Total();
	const int Loose = R.Bag(-1);
	const bool LowPower = F.Demand()>F.Supply();
	const bool Hot = F.Heat>70.f;
	const FLinearColor Ink(.008f,.013f,.02f), Slate(.025f,.042f,.057f), Track(.08f,.115f,.135f);
	const FLinearColor Gold(1,.65f,.14f), Mint(.24f,1,.84f), White(.98f,.95f,.89f), Dim(.58f,.67f,.72f);
	const FLinearColor Accent = Mountain::FleetColors[Row];
	const float X = Canvas->SizeX*.5f-630*U, Y = Canvas->SizeY*.5f-444*U;
	auto Box = [&](float Left, float Top, float Width, float Height, FLinearColor Color)
	{
		Panel(X+Left*U,Y+Top*U,Width*U,Height*U,Color);
	};
	auto Label = [&](const FString& S, float Left, float Top, int Size, FLinearColor Color, float Align = 0.f)
	{
		Text(S,X+Left*U,Y+Top*U,Size,Color,Align);
	};
	Panel(0,0,Canvas->SizeX,Canvas->SizeY,FLinearColor(.003f,.006f,.009f,.68f));
	Box(0,0,1260,888,Ink);
	Box(0,0,1260,4,Mint);
	Label(TEXT("FLOTILA"),28,18,33,White);
	Label(FString::Printf(TEXT("%d / %d robotů"),Count,FRobotFleet::MaxUnits),206,26,23,Mint);
	const AKopState* G = AKopState::Get(this);
	if (G && G->bRace)
	{
		const int Side = PC->Ch()->Side;
		const FMountainRun& Rival = G->Other(Side);
		Label(FString::Printf(TEXT("%s   /   Soupeř  %lld.%09lld %%"),Side ? TEXT("ZÁPAD") : TEXT("VÝCHOD"),
			Rival.Dug/1000000000LL,Rival.Dug%1000000000LL),416,30,18,Gold);
	}
	Label(TEXT("[V] Parta    [T] Talenty    [Esc] Zavřít"),1232,28,19,Dim,1);

	Box(28,78,1204,96,Slate);
	auto Metric = [&](float Left, const TCHAR* Title, const FString& Value, FLinearColor Color)
	{
		Label(Title,Left,91,17,Dim);
		Label(Value,Left,117,Value.Len()>19 ? 19 : 23,Color);
	};
	Metric(46,TEXT("POKLADNA"),FleetNumber(R.Cash)+TEXT(" Kč"),White);
	Metric(394,TEXT("DÍLY"),FleetNumber(F.Parts),White);
	Metric(626,TEXT("ODBĚR / VÝROBA"),FString::Printf(TEXT("%.0f / %.0f W"),F.Demand(),F.Supply()),LowPower ? Gold : Mint);
	Metric(862,TEXT("TEPLOTA"),FString::Printf(TEXT("%.0f / 100"),F.Heat),Hot ? Gold : Mint);
	Metric(1060,TEXT("VÝKON"),FString::Printf(TEXT("%.0f %%"),100.f*F.Efficiency()),LowPower || Hot ? Gold : Mint);
	Box(862,155,148,5,Track);
	if (F.Heat>0) Box(862,155,148*F.Heat/100.f,5,Hot ? Gold : Mint);
	Box(862+148*.7f,152,2,11,White);
	const bool Alert = LowPower || Hot || Loose>Mountain::GroundLimit/2;
	Box(28,196,5,27,Alert ? Gold : Mint);
	Label(FleetAdvice(R,Loose),48,196,20,Alert ? Gold : White);

	// Each row uses the same identifying paint as its robots in the tunnel.
	Label(TEXT("[1–8]   TYP ROBOTA"),46,256,17,Dim);
	Label(TEXT("POČET"),333,256,17,Dim,1);
	Label(TEXT("STUPEŇ"),442,256,17,Dim,1);
	Label(TEXT("VÝKON TYPU"),650,256,17,Dim,1);
	for (int i=0; i<FRobotFleet::RoleCount; ++i)
	{
		const float Top = 294+i*50;
		const bool Locked = Count<F.Required(i);
		const bool Selected = i==Row;
		const FLinearColor Paint = Mountain::FleetColors[i];
		const FLinearColor Main = Selected || !Locked ? White : Dim;
		Box(28,Top,642,46,Selected ? FLinearColor(.065f,.115f,.135f) : Slate);
		Box(28,Top,Selected ? 8 : 3,46,Paint);
		Label(FString::Printf(TEXT("[%d]"),i+1),47,Top+10,19,Main);
		Label(FleetNames[i],89,Top+10,19,Main);
		Label(FString::Printf(TEXT("%d / %d"),F.Counts[i],F.Cap(i)),333,Top+10,19,Main,1);
		for (int n=0; n<FRobotFleet::MaxTier; ++n)
			Box(369+n*16,Top+19,13,8,n<F.Tiers[i] ? Paint : Track);
		const FString State = Locked ? FString::Printf(TEXT("Od %d robotů"),F.Required(i)) :
			!F.Counts[i] ? TEXT("K dispozici") : !F.Enabled[i] ? TEXT("Vypnuto") : FleetRate(F,i);
		Label(State,650,Top+10,18,F.Active(i) ? Mint : F.Counts[i] ? Gold : Dim,1);
	}

	Box(690,246,542,444,Slate);
	Box(690,246,542,4,Accent);
	Label(FleetNames[Row],710,264,26,White);
	Label(FString::Printf(TEXT("Stupeň  %d / %d"),F.Tiers[Row],FRobotFleet::MaxTier),1212,270,18,Dim,1);
	const TCHAR* Job[] = {
		TEXT("Kope do stěny a nechává hlínu na zemi."),
		TEXT("Posbírá hroudy a prodá je u výkupu."),
		TEXT("Připraví horníkům zlato za trojnásobek ceny."),
		TEXT("Zvýší cenu upravené hroudy o 50 %."),
		TEXT("Chladí flotilu. Nad 70 klesá její výkon."),
		TEXT("Dodává proud i při přetížení sítě."),
		TEXT("Za zpracovanou hroudu přidá díl navíc."),
		TEXT("Odstřel má 12× větší sílu než základ nástroje.")
	};
	Label(Job[Row],710,306,19,White);
	FString Detail;
	switch (Row)
	{
	case 0: Detail = FString::Printf(TEXT("Tempo   %s    •    Síla záběru  %s"),*FleetRate(F,0),*FleetNumber((Mountain::Power(R.Levels[0],R.Escapes)+1)/2)); break;
	case 1: Detail = FString::Printf(TEXT("Kapacita na kurýra  %d    •    Rychlost  %s"),F.CargoCap(),*FleetRate(F,1)); break;
	case 2: Detail = FString::Printf(TEXT("Zlaté záběry v zásobě   %d"),int(F.Scan)); break;
	case 3: Detail = FString::Printf(TEXT("Připravené úpravy   %d"),int(F.Polish)); break;
	case 4: Detail = FString::Printf(TEXT("Chlazení celkem   %s"),*FleetRate(F,4)); break;
	case 5: Detail = FString::Printf(TEXT("Základna  22 W    •    Generátory  %s"),*FleetRate(F,5)); break;
	case 6: Detail = FString::Printf(TEXT("Připravené díly navíc   %d"),int(F.Fabrication)); break;
	case 7: Detail = FString::Printf(TEXT("Příprava   %.0f %%    •    Síla  %s"),100.f*F.Blast,*FleetNumber(12LL*Mountain::Power(R.Levels[0],R.Escapes))); break;
	}
	Label(Detail,710,336,18,Dim);

	// Preview the exact sequence of transactions, including rising prices and both caps.
	int64 RemainingCash = R.Cash;
	FRobotFleet Preview = F;
	int Quantity = 0;
	while (Quantity<5 && Preview.Buy(Row,RemainingCash)) ++Quantity;
	auto Command = [&](float Top, const FString& Action, const FString& Effect, bool Ready)
	{
		Box(710,Top,502,1,Track);
		Label(Action,710,Top+10,18,Ready ? White : Dim);
		Label(Effect,1212,Top+10,18,Ready ? Mint : Dim,1);
	};
	const bool Locked = Count<F.Required(Row);
	const FString Price = Locked ? FString::Printf(TEXT("Potřebuješ %d robotů"),F.Required(Row)) :
		!F.Price(Row) ? TEXT("Dosažen limit") : FleetCost(F.Price(Row),F.BuildParts(Row));
	Command(378,TEXT("[Enter]  Koupit 1"),Price,Quantity>0);
	const FString Missing = Locked || !F.Price(Row) ? TEXT("Nákup nedostupný") :
		R.Cash<F.Price(Row) ? (F.Parts<F.BuildParts(Row) ? TEXT("Chybí peníze i díly") : TEXT("Chybí peníze")) : TEXT("Chybí díly");
	Command(423,Quantity ? FString::Printf(TEXT("[K]  Koupit %d"),Quantity) : FString(TEXT("[K]  Koupit až 5")),
		Quantity ? FleetCost(R.Cash-RemainingCash,F.Parts-Preview.Parts) : Missing,Quantity>0);
	const int64 Research = F.UpgradeCost(Row);
	const FString Upgrade = !F.Counts[Row] ? TEXT("Nejdřív kup robota") : !Research ? TEXT("Maximum") :
		FString::Printf(TEXT("%s   •   %s dílů"),Row==1 ? TEXT("+2 místa, +18 % tempa") : TEXT("+24 % základu"),*FleetNumber(Research));
	Command(468,TEXT("[U]  Vylepšit"),Upgrade,F.Counts[Row] && Research && F.Parts>=Research);
	Command(513,F.Enabled[Row] ? TEXT("[X]  Vypnout typ") : TEXT("[X]  Zapnout typ"),
		FString::Printf(TEXT("Zapnuto   %d / %d"),F.Active(Row),F.Counts[Row]),F.Counts[Row]>0);
	const TCHAR* Priorities[] = { TEXT("Nejbližší hrouda"),TEXT("Nejdřív zlato"),TEXT("Nejdřív nejdražší") };
	Command(558,TEXT("[P]  Priorita odvozu"),Priorities[F.Priority],true);
	const FString Boost = F.Boost>0 ? FString::Printf(TEXT("Aktivní ještě %d s"),FMath::CeilToInt(F.Boost)) :
		F.Cooldown>0 ? FString::Printf(TEXT("Za %d s"),FMath::CeilToInt(F.Cooldown)) :
		FString::Printf(TEXT("%.1f s   •   %lld dílů"),F.BoostDuration(),F.BoostCost()).Replace(TEXT("."),TEXT(","));
	Command(603,TEXT("[O]  Turbo   +75 %"),Boost,F.Boost>0 || (Count && F.Cooldown<=0 && F.Parts>=F.BoostCost()));
	Label(TEXT("Každá prodaná hrouda přidá jeden díl."),710,652,18,Dim);

	int Load = R.Bag(Mountain::HaulerId);
	for (const FFleetRoute& Route : F.Routes) Load += Route.Load;
	for (const FFleetRoute& Route : R.Crew.Porters) Load += Route.Load;
	Box(28,712,1204,2,Track);
	Label(FString::Printf(TEXT("Na zemi   %d / %d"),Loose,Mountain::GroundLimit),28,733,19,White);
	Label(FString::Printf(TEXT("Na cestě   %d"),Load),243,733,19,White);
	Label(TEXT("Doručeno   ")+FleetNumber(F.Delivered),448,733,19,White);
	Label(TEXT("Tržby za odvoz   ")+FleetNumber(F.Revenue)+TEXT(" Kč"),1232,733,19,White,1);
	Label(FString::Printf(TEXT("Trvalé plány   %d / %d    •    Za další horu získáš 1 plán, při 40 robotech 2 a při 100 robotech 3. Každý přidá 1,5 %% k výkonu."),
		F.Blueprints,FRobotFleet::MaxBlueprints),28,775,18,Dim);
	Box(28,822,1204,46,Slate);
	if (Toasts.Num())
		Label(Toasts.Last().Msg,630,833,19,Toasts.Last().Tone==2 ? Gold : Mint,.5f);
	else
		Label(TEXT("[1–8] nebo [↑] [↓]   Vybrat typ       •       [Enter]   Koupit jednoho       •       [K]   Koupit až pět podle rozpočtu"),630,833,19,White,.5f);
}
