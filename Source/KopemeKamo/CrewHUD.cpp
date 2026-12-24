#include "Kop.h"
#include "Engine/Canvas.h"

namespace
{
	FString CrewMoney(int64 Value)
	{
		FString Out = FString::Printf(TEXT("%lld"),Value);
		for (int I=Out.Len()-3; I>0; I-=3) Out.InsertAt(I,TEXT(' '));
		return Out+TEXT(" Kč");
	}

	FString CrewBenefit(const FShiftCrew& C, int Row)
	{
		switch (Row)
		{
		case FShiftCrew::Miner: return FString::Printf(TEXT("%.2f záběrů/s"),C.Rate()).Replace(TEXT("."),TEXT(","));
		case FShiftCrew::Porter: return FString::Printf(TEXT("%d míst celkem"),C.Owned[Row]*C.Capacity());
		case FShiftCrew::Foreman: return FString::Printf(TEXT("+%d %% síly"),C.RallyPercent());
		case FShiftCrew::Broker: return FString::Printf(TEXT("+%d %% k ceně"),C.Margin());
		case FShiftCrew::Rake: return FString::Printf(TEXT("%d ks / %d cm"),1+C.Owned[Row],C.Reach());
		case FShiftCrew::Lamp: return FString::Printf(TEXT("Poloměr %d cm"),C.Radius());
		case FShiftCrew::Boots: return FString::Printf(TEXT("+%d %% tempa"),15*C.Owned[Row]);
		default: return C.BlastPower() ? FString::Printf(TEXT("%d× síla"),C.BlastPower()) : FString(TEXT("Bez náloží"));
		}
	}
}

void AKopHUD::DrawCrew(const FMountainRun& R, AKopPC* PC)
{
	const FShiftCrew& C = R.Crew;
	const int Row = PC->CrewRow;
	const bool People = Row<4;
	const int64 Price = C.Price(Row);
	const bool Ready = Price && R.Cash>=Price;
	const int Fee = C.Tuition(Row);
	const FLinearColor Ink(.008f,.013f,.02f), Slate(.025f,.042f,.057f), Track(.08f,.115f,.135f);
	const FLinearColor Gold(1,.65f,.14f), Mint(.24f,1,.84f), White(.98f,.95f,.89f), Dim(.58f,.67f,.72f);
	const FLinearColor Accent = People ? Gold : Mint;
	const float X = Canvas->SizeX*.5f-610*U, Y = Canvas->SizeY*.5f-404*U;
	auto Box = [&](float A, float B, float W, float H, FLinearColor Color)
	{
		Panel(X+A*U,Y+B*U,W*U,H*U,Color);
	};
	auto Label = [&](const FString& S, float A, float B, int Size, FLinearColor Color, float Align=0.f)
	{
		Text(S,X+A*U,Y+B*U,Size,Color,Align);
	};
	Panel(0,0,Canvas->SizeX,Canvas->SizeY,FLinearColor(.003f,.006f,.009f,.68f));
	Box(0,0,1220,808,Ink);
	Box(0,0,1220,4,Accent);
	Label(TEXT("PARTA A VÝBAVA"),28,22,32,White);
	Label(FString::Printf(TEXT("%d / 24 lidí"),C.Size()),356,32,20,Gold);
	Label(TEXT("[B]  Flotila      [T]  Talenty      [V] / [Esc]  Zavřít"),1192,30,19,Dim,1);
	Box(28,85,1164,85,Slate);
	Label(TEXT("POKLADNA"),46,94,16,Dim);
	Label(CrewMoney(R.Cash),46,121,22,White);
	Label(TEXT("DÍLY NA VÝCVIK"),399,94,16,Dim);
	Label(FString::Printf(TEXT("%lld"),R.Fleet.Parts),399,121,22,Mint);
	Label(TEXT("ZÁBĚRY KOPÁČŮ"),652,94,16,Dim);
	Label(FString::Printf(TEXT("%lld"),C.Cuts),652,121,22,White);
	Label(TEXT("DORUČILI NOSIČI"),922,94,16,Dim);
	Label(FString::Printf(TEXT("%lld"),C.Hauled),922,121,22,White);

	for (int I=0; I<FShiftCrew::Slots; ++I)
	{
		const float Top = 222+I*55+(I>=4 ? 45 : 0);
		const FLinearColor Paint = I<4 ? Gold : Mint;
		if (I==0 || I==4)
		{
			Label(I==0 ? TEXT("NÁBOR") : TEXT("VÝBAVA"),36,Top-31,17,Paint);
			Label(I==0 ? TEXT("POČET") : TEXT("STUPEŇ"),350,Top-31,16,Dim,1);
			Label(TEXT("DALŠÍ NÁKUP"),606,Top-31,16,Dim,1);
		}
		Box(28,Top,600,50,Row==I ? FLinearColor(.065f,.115f,.135f) : Slate);
		if (Row==I) Box(28,Top,6,50,Paint);
		Label(FString::Printf(TEXT("[%d]"),I+1),47,Top+11,19,Paint);
		Label(FShiftCrew::Name(I),93,Top+11,20,White);
		Label(FString::Printf(TEXT("%d / %d"),C.Owned[I],C.Limit(I)),350,Top+11,19,White,1);
		const int64 Ask = C.Price(I);
		Label(Ask ? CrewMoney(Ask) : FString(TEXT("Maximum")),606,Top+11,19,Ask && Ask<=R.Cash ? Mint : Dim,1);
	}
	const TCHAR* Purpose[] = {
		TEXT("Kope silou tvého nástroje i bez proudu."), TEXT("Sbírá hroudy a nosí je k výkupu."),
		TEXT("Ruční zásah zlata povzbudí celou partu."), TEXT("Vyjedná lepší cenu za každý náklad."),
		TEXT("Klávesou [E] sebereš víc hroud najednou."), TEXT("Zvětší zlatý terč přímo na stěně."),
		TEXT("S nákladem v batohu běžíš rychleji."), TEXT("Čtyři ruční zásahy zlata nabijí odstřel.")
	};
	const TCHAR* Tip[] = {
		TEXT("Když je zem plná, potřebuješ nosiče."), TEXT("Prioritu sdílí s kurýry ve flotile [B]."),
		TEXT("Na 12 s posílí tebe i kopáče. Zásah čas obnoví."), TEXT("Bonus platí i pro nosiče a roboty."),
		TEXT("Při kopání drž [E] a seber hroudu před roboty."), TEXT("Každý stupeň přidá 5 cm k poloměru."),
		TEXT("Stačí jedna hrouda. Každý stupeň přidá 15 %."), TEXT("Zamiř na stěnu a stiskni [Q]. Zlato platí 3×.")
	};
	const TCHAR* Training[] = {
		TEXT("+25 % základního tempa"), TEXT("+1 místo a +0,45 m/s"),
		TEXT("+5 bodů k bonusu za předáka"), TEXT("+1 bod k bonusu za obchodníka")
	};
	Box(648,192,544,510,Slate);
	Box(648,192,544,4,Accent);
	Label(FShiftCrew::Name(Row),672,213,29,White);
	Label(Purpose[Row],672,262,19,White);
	Label(Tip[Row],672,292,18,Dim);
	Label(TEXT("TEĎ"),672,350,16,Dim);
	Label(CrewBenefit(C,Row),672,377,21,White);
	if (Price)
	{
		FShiftCrew Next = C;
		++Next.Owned[Row];
		Label(TEXT("PO NÁKUPU"),932,350,16,Dim);
		Label(CrewBenefit(Next,Row),932,377,21,Accent);
	}
	Box(672,427,496,50,Ready ? FLinearColor(.035f,.18f,.155f) : Track);
	Label(!Price ? TEXT("Maximum") : People ? TEXT("[Enter]  Najmout") : TEXT("[Enter]  Koupit"),686,439,19,Ready ? White : Dim);
	if (Price) Label(Ready ? CrewMoney(Price) : TEXT("Chybí ")+CrewMoney(Price-R.Cash),1154,439,18,Ready ? Mint : Gold,1);
	if (People)
	{
		Label(FString::Printf(TEXT("[U]  Výcvik    %d / 4"),C.Training[Row]),672,501,20,White);
		Label(Fee ? FString::Printf(TEXT("%d dílů"),Fee) : C.Owned[Row] ? TEXT("Maximum") : TEXT("Nejdřív nábor"),
			1168,501,18,Fee && R.Fleet.Parts>=Fee ? Mint : Dim,1);
		Label(Training[Row],672,537,18,Dim);
		if (Row<2 && C.Owned[Row])
			Label((Row==0 ? C.bRest : C.bStandBy) ? TEXT("[X] Obnovit práci") : TEXT("[X] Pozastavit práci"),672,615,20,Gold);
		if (Row==2) Label(FString::Printf(TEXT("Zbývá %d s povzbuzení"),FMath::CeilToInt(C.Rush)),672,615,19,Gold);
		if (Row==3) Label(TEXT("Vyděláno navíc   ")+CrewMoney(C.Commission),672,615,19,Gold);
	}
	else if (Row==FShiftCrew::Blaster)
	{
		Label(FString::Printf(TEXT("Nálože   %d / 3"),C.Sparks/4),672,515,20,White);
		for (int J=0; J<12; ++J) Box(672+J*40+J/4*10,562,34,12,J<C.Sparks ? Gold : Track);
	}
	Label(TEXT("Parta i výbava platí do konce této hory."),672,660,17,Dim);
	Box(28,733,1164,51,Slate);
	if (Toasts.Num()) Label(Toasts.Last().Msg,610,745,19,Toasts.Last().Tone==2 ? Gold : Mint,.5f);
	else Label(TEXT("[1–8] nebo [↑] [↓]   Vybrat      •      [Enter]   Nákup      •      [U]   Výcvik celé profese      •      [X]   Pauza kopáčů či nosičů"),610,746,18,White,.5f);
}
