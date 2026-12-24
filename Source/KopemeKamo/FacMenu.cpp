// The windows of the factory. Goods are pictures in drawers; text only explains.
#include "FacMenu.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWrapBox.h"

using namespace Factory;
using namespace Ui;

const TCHAR* const FFacBook::WhyText[NumWhys] = { TEXT("pracuje"), TEXT("chybí materiál"), TEXT("nemá kam dávat"), TEXT("málo proudu"), TEXT("vyber, co má vyrábět"), TEXT("ložisko je vyčerpané, jede pomalu"), TEXT("rozbitý"), TEXT("vypnutý"), TEXT("zásoba stačí") };
const TCHAR* const FFacBook::JobName[NumJobs] = { TEXT("Volno"), TEXT("Kopáč"), TEXT("Nosič"), TEXT("Opravář"), TEXT("Vozík"), TEXT("Stavitel"), TEXT("Razič") };

const TCHAR* const FFacBook::TraitName[NumTraits] = { TEXT("Měkká skála"), TEXT("Bohaté žíly"), TEXT("Krystalová hora"), TEXT("Plyn a poklady"), TEXT("Mráz"), TEXT("Magnetická bouře"), TEXT("Podzemní řeka"), TEXT("Nákupní horečka"), TEXT("Skřetí město"), TEXT("Výprodej robotů"), TEXT("Sopka") };
FString FFacBook::TraitText(const Plant& P, Trait T)
{
	switch (T)
	{
	case Soft: return TEXT("Kope se skoro dvakrát rychleji");
	case Rich: return TEXT("Ložiska vydrží déle, vrtáky jedou o 30 % rychleji");
	case Crystals: return TEXT("Krystalů je víc a jsou blíž");
	case Gassy: return TEXT("Víc plynu ve skále, ale i víc beden");
	case Frost: return TEXT("Pece jedou o 20 % pomaleji, montáž o 40 % rychleji");
	case Magnet: return TEXT("Pásy jedou o polovinu rychleji, roboti o 20 % pomaleji");
	case River: return TEXT("Proud zadarmo pro prvních pár strojů");
	case Fever: return FString::Printf(TEXT("Výkup platí dvojnásob za zboží: %s"),Hall::ItemName[P.Favourite()]);
	case Goblins: return TEXT("Tři skřeti místo jednoho a chtějí jen 5 želez");
	case Cheap: return TEXT("Roboti stojí o 40 % méně");
	case Volcano: return TEXT("Uhlí hoří déle, pece jedou o 20 % rychleji");
	default: return FString();
	}
}
int32 FFacBook::TraitPic(const Plant& P, Trait T)
{
	const int32 Id[NumTraits] = { Pic::Pickaxe, Pic::Of(Extractor), Crystal, Pic::Site+Cache, Pic::Of(Assembler), Pic::Of(Belt), Pic::Bulb, P.Favourite(), Pic::Site+Goblin, Pic::Bot(Haul), Pic::Of(Furnace) };
	return Id[T];
}
const TCHAR* const FFacBook::CardName[NumCards] = { TEXT("Rychlé pece"), TEXT("Rychlá montáž"), TEXT("Ostré vrtáky"), TEXT("Dvojitá kola"), TEXT("Dvojité dráty"), TEXT("Dvojité nálože"), TEXT("Dvojité výztuhy"), TEXT("Dvojitá ocel"), TEXT("Dvojité cihly"), TEXT("Dva roboti"), TEXT("Obchodník"), TEXT("Silné ruce"), TEXT("Nic se nerozbije"), TEXT("Silná elektrárna"), TEXT("Velký odstřel"), TEXT("Balík peněz"), TEXT("Měkká vrstva"), TEXT("Rychlí roboti") };
FString FFacBook::CardText(const Plant& P, Perk C)
{
	switch (C)
	{
	case CFurnace: return TEXT("Pece jedou o polovinu rychleji");
	case CAssembler: return TEXT("Montáž jede o polovinu rychleji");
	case CDrill: return TEXT("Vrtáky jedou o polovinu rychleji");
	case CGear: case CWire: case CCharge: case CBrace: case CSteel: case CBrick: return TEXT("Ze stejného materiálu vyrobíš dvakrát tolik");
	case CBots: return TEXT("Dostaneš hned dva roboty zadarmo");
	case CMerchant: return TEXT("Výkup ti za všechno platí o 40 % víc");
	case CHands: return TEXT("Skálu rozkopeš dvakrát rychleji a do batohu se vejde o 20 kusů víc");
	case CTough: return TEXT("Tvoje stroje se už samy nerozbijí");
	case CPower: return TEXT("Máš o 20 víc proudu, bez uhlí");
	case CBlast: return TEXT("Nálož odstřelí mnohem větší kus skály");
	case CCash: return FString::Printf(TEXT("Hned dostaneš %s"),*(Kop::Num(800+500*P.Picks)+TEXT(" Kč")));
	case CEase: return TEXT("Štít dostane zadarmo dvě pětiny toho, co teď chce");
	case CSwift: return TEXT("Všichni tvoji roboti jsou o polovinu rychlejší");
	default: return FString();
	}
}
int32 FFacBook::CardPic(Perk C)
{
	static const int32 Id[NumCards] = { Pic::Of(Furnace), Pic::Of(Assembler), Pic::Of(Extractor), Gear, Wire, Charge, Brace, Steel, Brick, Pic::Bot(Carry), Pic::Of(Seller), Pic::Pickaxe, Pic::Bot(Fix), Pic::Bulb, Pic::Of(Rock), Pic::Coin, Pic::Cutter, Pic::Bot(Haul) };
	return Id[C];
}

static FString Money(int64 V) { return Kop::Num(V)+TEXT(" Kč"); }
static FString Clock(float S) { return FString::Printf(TEXT("%d:%02d"),int(S)/60,int(S)%60); }

// ------------------------------------------------------------------ small parts

SW FFacBook::Text(const FString& S, int Size, FLinearColor C, const ANSICHAR* Kind, bool bWrap, ETextJustify::Type Just)
{
	Mark(GetTypeHash(S)); Mark(GetTypeHash(C));
	return SNew(STextBlock).Text(FText::FromString(S)).Font(Face(Size,Kind)).ColorAndOpacity(C).AutoWrapText(bWrap).Justification(Just);
}

SW FFacBook::Img(int32 Id, float Size, float Alpha)
{
	Mark(Id*8+int(Alpha*7));
	return SNew(SBox).WidthOverride(Size).HeightOverride(Size)[SNew(SImage).Image(Pic::Brush(Id,Size)).ColorAndOpacity(FLinearColor(1,1,1,Alpha))];
}

SW FFacBook::Plate(SW In, FMargin Pad, const FSlateBrush* Look) { return SNew(SBorder).BorderImage(Look ? Look : Ui::Row()).Padding(Pad)[In]; }

SW FFacBook::Press(SW In, bool bOk, TFunction<void()> Fn, const FButtonStyle* Look, FMargin Pad)
{
	Mark(bOk+3); Mark(GetTypeHash(Look));
	// Reacts to the press itself: the page may be redrawn before the button is released.
	return SNew(SButton).IsFocusable(false).ClickMethod(EButtonClickMethod::MouseDown).ButtonStyle(Look).HAlign(HAlign_Fill).VAlign(VAlign_Center).ContentPadding(Pad).IsEnabled(bOk)
		.OnClicked_Lambda([Fn = MoveTemp(Fn)] { Fn(); return FReply::Handled(); })[In];
}

SW FFacBook::Push(const FString& S, bool bOk, TFunction<void()> Fn, bool bMain, int Size)
{
	return Press(Text(S,Size,!bOk ? CDim : bMain ? CInk : CWhite,"Bold",false,ETextJustify::Center),bOk,MoveTemp(Fn),&Btn(bMain),FMargin(14,8));
}

SW FFacBook::Bar(float Part, FLinearColor C, float Tall)
{
	Part = FMath::Clamp(Part,0.f,1.f);
	Mark(int(Part*200)); Mark(GetTypeHash(C));
	static const FSlateColorBrush Full(FLinearColor::White);
	return SNew(SBox).HeightOverride(Tall)[SNew(SBorder).BorderImage(Well()).Padding(FMargin(2))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(FMath::Max(Part,.0001f))[SNew(SBorder).BorderImage(&Full).BorderBackgroundColor(C).Visibility(Part > 0 ? EVisibility::HitTestInvisible : EVisibility::Hidden)]
		+ SHorizontalBox::Slot().FillWidth(FMath::Max(1-Part,.0001f))[SNew(SBox)]
	]];
}

// Picture with a number, used wherever goods are only mentioned.
SW FFacBook::Chip(int32 Id, const FString& S, float Size, FLinearColor C)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Img(Id,Size)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5,0,14,0)[Text(S,FMath::Clamp(int(Size*.42f),14,24),C,"BoldCondensed")];
}

SW FFacBook::Side(Item What, int N, int64 Cash, float Size)
{
	TSharedRef<SHorizontalBox> H1 = SNew(SHorizontalBox);
	if (N) H1->AddSlot().AutoWidth()[Chip(What,FString::Printf(TEXT("%d×"),N),Size)];
	if (Cash) H1->AddSlot().AutoWidth()[Chip(Pic::Coin,Money(Cash),Size)];
	return H1;
}

const FButtonStyle* FFacBook::Look(bool bOn)
{
	static const FButtonStyle A = MakeBtn(CWell,Hex(0x0B1615),1.f), B = MakeBtn(Hex(0x24423F),CGold,4.f);
	return bOn ? &B : &A;
}

// One drawer of the cabinet: the thing, how many there are, and a paper label with its name.
SW FFacBook::Drawer(int32 I, int N, bool bOn, TFunction<void()> Fn, float Size, bool bLabel)
{
	const bool bAny = N != 0;
	const bool bMissing = !P.Out() && std::any_of(std::begin(P.Asks(P.Phase)),std::end(P.Asks(P.Phase)),[I](const Need& D) { return D.N && D.What == I; });
	TSharedRef<SOverlay> In = SNew(SOverlay)
		+ SOverlay::Slot().HAlign(bLabel ? HAlign_Center : HAlign_Left).VAlign(bLabel ? VAlign_Center : VAlign_Top).Padding(bLabel ? 0 : 5,4,0,bLabel ? 8 : 0)[Img(I,Size*.62f,bAny ? 1.f : .28f)];
	if (N >= 0) if (bLabel || bAny) In->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0,0,bLabel ? 8 : 5,0)[Text(FString::FromInt(N),bLabel ? 22 : 17,bAny ? CWhite : CDim,"BoldCondensed")];
	if (bLabel && bMissing) In->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0,5,6,0)[Img(Pic::Cutter,26)];
	if (bLabel && H.Rate[I] >= .5f) In->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(8,3,0,0)[Text(FString::Printf(TEXT("+%.0f"),H.Rate[I]),15,CGood,"BoldCondensed")];
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(Size*(bLabel ? .74f : .8f))[In]];
	if (bLabel) V->AddSlot().AutoHeight().Padding(7,0,7,7)[Plate(Text(Hall::ItemName[I],14,CInk,"BoldCondensed",false,ETextJustify::Center),FMargin(2,2),Paper())];
	return SNew(SBox).WidthOverride(Size)[Press(V,true,MoveTemp(Fn),Look(bOn),FMargin(0))];
}

static const FSlateBrush* Layer(int I)
{
	static const FSlateColorBrush B[Phases] = { FSlateColorBrush(Hex(0x7A5638)), FSlateColorBrush(Hex(0x3F7A62)), FSlateColorBrush(Hex(0xA58A5E)), FSlateColorBrush(Hex(0x7A559C)), FSlateColorBrush(Hex(0x6FA3B8)), FSlateColorBrush(Hex(0x9C3B3B)), FSlateColorBrush(Hex(0xC9D3D6)) };
	return &B[I];
}

// ------------------------------------------------------------------ overview

// A cut through the mountain with both tunnels in it. The race is the first thing to see.
SW FFacBook::Mountain()
{
	TSharedRef<SHorizontalBox> Rock = SNew(SHorizontalBox);
	for (int I=0; I<Phases; ++I)
		Rock->AddSlot().FillWidth(1)[SNew(SBorder).BorderImage(Layer(I)).Padding(FMargin(12,6)).VAlign(VAlign_Top)[Text(Hall::LayerName[I],15,I == 6 || I == 2 || I == 4 ? CInk : CWhite,I == P.Phase ? "Black" : "Bold")]];
	auto Tunnel = [&](float Part, int32 Id, const FString& Name) -> SW
	{
		static const FSlateColorBrush Hole(Hex(0x0C1514)), Way(Hex(0xFFFFFF,.1f));
		Part = FMath::Clamp(Part,.0f,1.f);
		Mark(int(Part*300));
		return SNew(SBox).HeightOverride(50)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()[SNew(SBorder).BorderImage(&Way)]
			+ SOverlay::Slot()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(FMath::Max(Part,.0001f))[SNew(SBorder).BorderImage(&Hole)]
				+ SHorizontalBox::Slot().AutoWidth()[Img(Id,50)]
				+ SHorizontalBox::Slot().FillWidth(FMath::Max(1-Part,.0001f))[SNew(SBox)]
			]
			+ SOverlay::Slot().VAlign(VAlign_Center).HAlign(Part > .12f ? HAlign_Left : HAlign_Right).Padding(14,0)[Text(Name,16,Part > .12f ? CWhite : CInk)]
		];
	};
	TSharedRef<SVerticalBox> Lanes = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0,38,0,6)[Tunnel(P.Progress(),Pic::Cutter,FString::Printf(TEXT("Ty  %d %%"),int(P.Progress()*100)))];
	if (Pal) Lanes->AddSlot().AutoHeight().Padding(0,0,0,10)[Tunnel(Pal->Progress(),Pic::Bot(Fix),FString::Printf(TEXT("Kámoš  %d %%"),int(Pal->Progress()*100)))];
	else Lanes->AddSlot().AutoHeight().Padding(0,0,0,4)[SNew(SBox)];
	return SNew(SOverlay)+SOverlay::Slot()[Rock]+SOverlay::Slot()[Lanes];
}

SW FFacBook::Overview()
{
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().Padding(0,0,0,18)[Mountain()];
	if (P.Out()) V->AddSlot().AutoHeight()[Text(TEXT("Cesta ven je volná!"),34,CGold)];
	else
	{
		V->AddSlot().AutoHeight().Padding(0,0,0,8)[Text(TEXT("Tohle teď chce razicí štít"),20,CWhite)];
		TSharedRef<SHorizontalBox> Wants = SNew(SHorizontalBox);
		for (int I=0; I<3; ++I)
		{
			const Need& D = P.Asks(P.Phase)[I];
			if (!D.N) continue;
			const bool bDone = P.Given[I] >= D.N;
			FString Note = bDone ? FString(TEXT("Hotovo")) : FString::Printf(TEXT("Na skladě %d, vyrábíš %.0f za minutu"),P.Store[D.What],H.Rate[D.What]);
			if (!bDone && P.Masters(D.What)) Note += TEXT("\nMáš na to kartu, vyjde ti dvojnásobek");
			else if (!bDone && Pal && Pal->Masters(D.What)) Note += FString::Printf(TEXT("\nKámoš to umí levněji, má %d"),Pal->Store[D.What]);
			Wants->AddSlot().FillWidth(1).Padding(0,0,I < 2 && P.Asks(P.Phase)[I+1].N ? 14 : 0,0)
			[Plate(SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Plate(Img(D.What,104),FMargin(8),Well())]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(16,0,0,0)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Text(Hall::ItemName[D.What],20,CWhite)]
					+ SVerticalBox::Slot().AutoHeight()[Text(FString::Printf(TEXT("%d / %d"),P.Given[I],D.N),30,bDone ? CGood : CGold,"BoldCondensed")]
					+ SVerticalBox::Slot().AutoHeight().Padding(0,2,0,6)[Bar(float(P.Given[I])/D.N,bDone ? CGood : CGold,14)]
					+ SVerticalBox::Slot().AutoHeight()[Text(Note,14,CDim,"Regular",true)]
				],FMargin(14))];
		}
		V->AddSlot().AutoHeight().Padding(0,0,0,18)[Wants];
	}

	auto Block = [&](const FString& Name, SW In) -> SW
	{
		return Plate(SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[Text(Name,17,CWhite)]+SVerticalBox::Slot().FillHeight(1)[In],FMargin(16,12));
	};
	TSharedRef<SHorizontalBox> Low = SNew(SHorizontalBox);
	// Electricity.
	const bool bWeak = P.Demand > P.Supply;
	Low->AddSlot().FillWidth(1).Padding(0,0,14,0)[Block(TEXT("Elektřina"),SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Chip(Pic::Of(Generator),FString::Printf(TEXT("%.0f z %.0f"),P.Demand,P.Supply),64,bWeak ? CRed : CWhite)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0,8)[Bar(P.Supply > 0 ? P.Demand/P.Supply : 1,bWeak ? CRed : CGood,14)]
		+ SVerticalBox::Slot().AutoHeight()[Text(bWeak ? TEXT("Nestačí, všechno jede pomaleji. Postav generátor a voz do něj uhlí.") : TEXT("Proudu je dost."),14,CDim,"Regular",true)])];
	// Machines.
	int Count[NumWhys] = {}, Total = 0;
	for (const Tile& T : P.Tiles) if (T.K == Extractor || T.K == Furnace || T.K == Assembler) { ++Count[T.State]; ++Total; }
	TSharedRef<SVerticalBox> Mach = SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight()[Chip(Pic::Of(Assembler),FString::Printf(TEXT("běží %d z %d"),Count[Working]+Count[Depleted],Total),64)];
	for (int I=1; I<NumWhys; ++I) if (Count[I]) Mach->AddSlot().AutoHeight().Padding(0,2,0,0)[Text(FString::Printf(TEXT("%d×  %s"),Count[I],WhyText[I]),14,I == Broken ? CRed : CDim,"Regular",true)];
	Low->AddSlot().FillWidth(1).Padding(0,0,14,0)[Block(TEXT("Stroje"),Mach)];
	// What comes next, or an order.
	if (P.Phase+1 < Phases)
	{
		TSharedRef<SVerticalBox> Next = SNew(SVerticalBox);
		for (const Need& D : P.Asks(P.Phase+1)) if (D.N) Next->AddSlot().AutoHeight().Padding(0,0,0,4)[Chip(D.What,FString::Printf(TEXT("%d×  %s"),D.N,Hall::ItemName[D.What]),42)];
		Low->AddSlot().FillWidth(1).Padding(0,0,14,0)[Block(TEXT("Další vrstva bude chtít"),Next)];
	}
	if (P.Lay) Low->AddSlot().FillWidth(1.2f)[Block(TEXT("Čím je tahle hora jiná"),Traits(56))];
	V->AddSlot().AutoHeight()[SNew(SBox).MinDesiredHeight(250)[Low]];
	if (P.Want.What)
		V->AddSlot().AutoHeight().Padding(0,16,0,0)[Plate(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Chip(P.Want.What,FString::Printf(TEXT("%d / %d"),P.Want.Have,P.Want.N),56,CGold)]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(FString::Printf(TEXT("Zakázka: pošli do výkupu %s. Zbývá %s"),Hall::ItemName[P.Want.What],*Clock(P.Want.Left)),16,CWhite)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Chip(Pic::Coin,Money(P.Want.Pay),44,CGold)],FMargin(14,8))];
	return V;
}

// ------------------------------------------------------------------ the mountain from above

// Everything is copied in, the page is built anew whenever something changes.
class SMine : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMine) {} SLATE_END_ARGS()
	static constexpr float Px = 14;
	struct FPic { FVector2f At; float Size; const FSlateBrush* Brush; };
	TArray<FLinearColor> Look;
	TArray<FPic> Pics;
	TArray<TArray<FVector2f>> Rays;
	TFunction<void(int)> Fn;
	void Construct(const FArguments&) {}
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Wide*Px,Factory::High*Px); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		static const FSlateColorBrush Full(FLinearColor::White);
		for (int Y=0; Y<Factory::High; ++Y) for (int X=0; X<Wide;)
		{
			const int From = X;
			const FLinearColor C = Look[Plant::At(X,Y)];
			while (X < Wide && Look[Plant::At(X,Y)] == C) ++X;
			FSlateDrawElement::MakeBox(Out,Layer,Geo.ToPaintGeometry(FVector2f((X-From)*Px+.6f,Px+.6f),FSlateLayoutTransform(FVector2f(From*Px,Y*Px))),&Full,ESlateDrawEffect::None,C);
		}
		// The four by four pieces one click marks.
		if (Hover.X >= 0)
		{
			const FVector2f A(Hover.X*4*Px,Hover.Y*4*Px); const float S = 4*Px;
			FSlateDrawElement::MakeLines(Out,Layer+1,Geo.ToPaintGeometry(),TArray<FVector2f>{ A, A+FVector2f(S,0), A+FVector2f(S,S), A+FVector2f(0,S), A },ESlateDrawEffect::None,CGold,true,2);
		}
		for (const auto& R : Rays) FSlateDrawElement::MakeLines(Out,Layer+1,Geo.ToPaintGeometry(),R,ESlateDrawEffect::None,FLinearColor(.12f,1.f,.8f,.85f),true,2.5f);
		for (const FPic& P : Pics) FSlateDrawElement::MakeBox(Out,Layer+2,Geo.ToPaintGeometry(FVector2f(P.Size,P.Size),FSlateLayoutTransform(P.At*Px-FVector2f(P.Size,P.Size)*.5f)),P.Brush,ESlateDrawEffect::None,FLinearColor::White);
		return Layer+3;
	}
	int At(const FGeometry& Geo, const FPointerEvent& E) const { const FVector2f Q = FVector2f(Geo.AbsoluteToLocal(E.GetScreenSpacePosition()))/Px; return Plant::In(FMath::FloorToInt(Q.X),FMath::FloorToInt(Q.Y)) ? Plant::At(FMath::FloorToInt(Q.X),FMath::FloorToInt(Q.Y)) : -1; }
	virtual FReply OnMouseButtonDown(const FGeometry& Geo, const FPointerEvent& E) override { if (const int I = At(Geo,E); I >= 0 && Fn) Fn(I); return FReply::Handled(); }
	virtual FReply OnMouseMove(const FGeometry& Geo, const FPointerEvent& E) override { const int I = At(Geo,E); Hover = I < 0 ? FIntPoint(-1,-1) : FIntPoint(I%Wide/4,I/Wide/4); Invalidate(EInvalidateWidgetReason::Paint); return FReply::Unhandled(); }
	virtual void OnMouseLeave(const FPointerEvent&) override { Hover = FIntPoint(-1,-1); }
	FIntPoint Hover = FIntPoint(-1,-1);
};

SW FFacBook::Map()
{
	TSharedRef<SMine> M = SNew(SMine);
	static const FLinearColor Deep[] = { Hex(0x5B4030), Hex(0x463F39), Hex(0x37424B), Hex(0x4A3339) };
	M->Look.SetNum(Wide*Factory::High);
	for (int I=0; I<Wide*Factory::High; ++I)
	{
		const Tile& T = P.Tiles[I];
		FLinearColor C = Deep[P.Hard(I)]*.8f;
		if (P.Known(I)) C = T.K == Shield ? CGold : T.K == Seller ? Hex(0xE39A2C) : IsLine(T.K) ? Hex(0x93A8A0) : T.K && T.K != Relic ? Hex(0x59B79B) : P.Ore[I] ? Hall::ItemColor(P.Ore[I])*1.15f : Hex(0xC6B695);
		else if (P.Ore[I] && P.Exposed(I)) C = Hall::ItemColor(P.Ore[I])*.9f;
		C.A = 1;
		M->Look[I] = C;
	}
	for (int I : P.Marks) M->Look[I] = FMath::Lerp(M->Look[I],Hex(0x3D8BFF),.75f);
	for (const FLinearColor& C : M->Look) Mark(GetTypeHash(C));
	auto Pin = [&](float X, float Y, int32 Id, float Size) { M->Pics.Add({ FVector2f(X,Y), Size, Pic::Brush(Id,Size) }); Mark(int(X*2)*977+int(Y*2)*13+Id); };
	for (const Spot& S : P.Spots) if (S.State && S.What < Cavern && !(S.What == Cache && S.State == 2)) Pin(S.I%Wide+.5f,S.I/Wide+.5f,Pic::Site+S.What,44);
	for (const Probe& R : P.Probes)
	{
		const FVector2f A(R.I%Wide+.5f,R.I/Wide+.5f), D(FMath::Cos(R.Yaw),FMath::Sin(R.Yaw));
		float L = 0; while (L < 90 && Plant::In(int(A.X+D.X*L),int(A.Y+D.Y*L))) L += .5f;
		M->Rays.Add({ A*SMine::Px, (A+D*L)*SMine::Px });
		Pin(A.X,A.Y,Pic::Eye,22);
	}
	for (const Bot& B : P.Bots) Pin(B.X+.5f,B.Y+.5f,Pic::Bot(B.Does),26);
	Pin(P.Head+1.2f,MidY+.5f,Pic::Cutter,40);
	if (PC.Me()) { const FVector At = (PC.Me()->GetActorLocation()-Hall::Origin(Who))/Hall::Cell; Pin(At.X,At.Y,Pic::Pickaxe,34); }
	int Diggers = 0;
	for (const Bot& B : P.Bots) Diggers += B.Does == Bore;
	AFacPC* Pc = &PC;
	M->Fn = [Pc](int I) { Pc->Do(Hall::MarkBlock,I); };

	TSharedRef<SVerticalBox> R = SNew(SVerticalBox);
	auto Head = [&](const FString& S) { R->AddSlot().AutoHeight().Padding(0,0,0,6)[Text(S,19,CWhite)]; };
	auto Say = [&](const FString& S, FLinearColor C = CDim) { R->AddSlot().AutoHeight().Padding(0,0,0,8)[Text(S,15,C,"Regular",true)]; };
	if (P.Lay) { Head(TEXT("Tahle hora")); R->AddSlot().AutoHeight().Padding(0,0,0,12)[Traits(44)]; }
	Head(TEXT("Kam se prokopat"));
	Say(TEXT("Klikni do mapy a razicí roboti tam vyrazí chodbu. Dalším kliknutím to zrušíš."));
	if (!Diggers) { Say(TEXT("Zatím nemáš žádného raziče."),CGold); R->AddSlot().AutoHeight().Padding(0,0,0,18)[Push(TEXT("Pořídit raziče"),true,[Pc] { Pc->OpenMenu(21); },true)]; }
	else R->AddSlot().AutoHeight().Padding(0,0,0,18)[Chip(Pic::Bot(Bore),P.Marks.empty() ? FString::Printf(TEXT("%d×  čeká"),Diggers) : FString::Printf(TEXT("%d×  zbývá %d"),Diggers,int(P.Marks.size())),46)];
	Head(TEXT("Co se skrývá ve skále"));
	int Hid = 0; for (const Spot& S : P.Spots) Hid += !S.State && S.What != Gas;
	Say(Hid ? FString::Printf(TEXT("Nenašel jsi ještě %d míst. Sonda ukáže směr k nejbližšímu. Kde se dvě čáry protnou, tam kopej."),Hid) : FString(TEXT("Našel jsi úplně všechno!")));
	R->AddSlot().AutoHeight().Padding(0,0,0,18)[Push(FString::Printf(TEXT("Vypustit sondu za %lld Kč  F"),P.ProbeCost()),Hid && P.Cash >= P.ProbeCost() && int(P.Probes.size()) < MaxProbes,[Pc] { Pc->SendProbe(); })];

	// Milestones, side by side with the friend or with the own record.
	auto Time = [](float S) { return S > 0 ? Clock(S) : FString(TEXT("–")); };
	auto Row = [&](const FString& A, const FString& B, const FString& C, FLinearColor CB, FLinearColor CC, FLinearColor CA)
	{
		R->AddSlot().AutoHeight().Padding(0,1)[SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1)[Text(A,15,CA,"Regular")]
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(66)[Text(B,16,CB,"BoldCondensed",false,ETextJustify::Right)]]+SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(74)[Text(C,16,CC,"BoldCondensed",false,ETextJustify::Right)]]];
	};
	Row(FString::Printf(TEXT("Závod  %s"),*Clock(P.Time)),TEXT("Ty"),Pal ? TEXT("Kámoš") : TEXT("Rekord"),CWhite,CWhite,CWhite);
	for (int I=0; I<NumMoments; ++I)
	{
		const float A = P.Splits[I], B = Pal ? Pal->Splits[I] : AFacPC::Best()[I];
		Row(AFacPC::MomentName[I],Time(A),Time(B),A > 0 && (B <= 0 || A <= B) ? CGood : CWhite,B > 0 && (A <= 0 || B < A) ? CGold : CDim,A > 0 ? CWhite : CDim);
	}
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[Plate(M,FMargin(10),Well())]
		+ SHorizontalBox::Slot().FillWidth(1).Padding(18,0,0,0)[Plate(R,FMargin(18,14))];
}

// ------------------------------------------------------------------ store, chest and sorter

SW FFacBook::Limits(Item I)
{
	TSharedRef<SHorizontalBox> L = SNew(SHorizontalBox);
	for (int N : Factory::Limits)
		L->AddSlot().FillWidth(1).Padding(0,0,4,0)[Press(Text(N ? FString::FromInt(N) : FString(TEXT("bez")),15,P.Limit[I] == N ? CInk : CWhite,"BoldCondensed",false,ETextJustify::Center),true,Do(Hall::Limit,I,N),&Btn(P.Limit[I] == N),FMargin(4,7))];
	return L;
}

SW FFacBook::Store()
{
	const Tile* Box = PC.MenuKind == 25 && Plant::Inside(PC.Selected) ? &P.Tiles[PC.Selected] : nullptr;
	const bool bSort = Box && Box->K == Sorter, bChest = Box && Box->K == Chest;
	TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
	auto Drawers = [&](const FString& Name, int From, int To)
	{
		TSharedRef<SHorizontalBox> L = SNew(SHorizontalBox);
		for (int I=From; I<=To; ++I)
			L->AddSlot().AutoWidth().Padding(0,0,8,0)[Drawer(I,bSort ? -1 : P.Store[I],bSort ? Box->Set == I : PC.Shown == I,[this2 = &PC,I,bSort] { this2->Shown = I; if (bSort) this2->Do(Hall::Recipe,this2->Selected,I); },136)];
		Left->AddSlot().AutoHeight().Padding(0,0,0,4)[Text(Name,17,CWhite)];
		Left->AddSlot().AutoHeight().Padding(0,0,0,12)[L];
	};
	if (!bSort)
	{
		// The bag: one slot for each kind, empty slots show there is still room.
		TSharedRef<SHorizontalBox> Bag = SNew(SHorizontalBox);
		int Kinds = 0;
		for (int I=1; I<NumItems; ++I) if (P.Bag[I] && Kinds < 9) { ++Kinds; Bag->AddSlot().AutoWidth().Padding(0,0,8,0)[Drawer(I,P.Bag[I],false,[this2 = &PC,I] { this2->Shown = I; },105,false)]; }
		for (; Kinds<9; ++Kinds) Bag->AddSlot().AutoWidth().Padding(0,0,8,0)[SNew(SBox).WidthOverride(105).HeightOverride(84)[SNew(SBorder).BorderImage(Well())]];
		Left->AddSlot().AutoHeight().Padding(0,0,0,4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[Text(FString::Printf(TEXT("Batoh  %d / %d"),P.Bagged(),P.BagMax()),17,P.Bagged() >= P.BagMax() ? CGold : CWhite)]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(16,0,0,0)[Text(TEXT("U výkupu, stroje nebo skladu ho klávesou E vyprázdníš"),14,CDim,"Regular")]
		];
		Left->AddSlot().AutoHeight().Padding(0,0,0,14)[Bag];
	}
	Drawers(TEXT("Ze země"),Stone,Crystal);
	Drawers(TEXT("Z pece"),Iron,Brick);
	Drawers(TEXT("Z montáže"),Wire,Charge);

	// Right: everything about the chosen thing.
	const Item I = Item(FMath::Clamp(bSort && Box->Set ? int32(Box->Set) : PC.Shown,1,NumItems-1));
	TSharedRef<SVerticalBox> D = SNew(SVerticalBox);
	auto Line = [&](const FString& A, const FString& B, FLinearColor C = CWhite)
	{
		D->AddSlot().AutoHeight().Padding(0,2)[SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(A,15,CDim,"Regular")]+SHorizontalBox::Slot().AutoWidth()[Text(B,19,C,"BoldCondensed")]];
	};
	D->AddSlot().AutoHeight().HAlign(HAlign_Center)[Img(I,150)];
	D->AddSlot().AutoHeight().Padding(0,4,0,10)[Text(Hall::ItemName[I],28,CWhite,"Bold",false,ETextJustify::Center)];
	if (bSort)
	{
		D->AddSlot().AutoHeight().Padding(0,0,0,14)[Text(Box->Set ? TEXT("Tohle projede třídičem rovně. Všechno ostatní odbočí do stran.") : TEXT("Klikni vlevo na věc, která má jet rovně. Ostatní odbočí do stran."),16,CDim,"Regular",true)];
		D->AddSlot().AutoHeight()[Push(TEXT("Zrušit výběr"),Box->Set != 0,Do(Hall::Recipe,PC.Selected,0))];
	}
	else
	{
		Line(TEXT("Na skladě"),FString::Printf(TEXT("%d ks"),P.Store[I]));
		Line(TEXT("Vyrábíš"),FString::Printf(TEXT("%.0f za minutu"),H.Rate[I]),H.Rate[I] >= .5f ? CGood : CDim);
		Line(TEXT("Výkup platí"),FString::Printf(TEXT("%.1f Kč"),P.SellPrice(I)).Replace(TEXT("."),TEXT(",")),P.Press[I] > .3f ? CRed : CGold);
		if (P.Press[I] > .05f) D->AddSlot().AutoHeight()[Text(TEXT("Cena je sražená, prodáváš toho moc. Za chvíli se zvedne."),14,CDim,"Regular",true)];
		if (bChest)
		{
			const bool bOut = Box->Set == I, bFull = !Box->Set && P.Outlets() >= MaxOutlets;
			D->AddSlot().AutoHeight().Padding(0,12,0,6)[Push(TEXT("Vzít do batohu"),P.Store[I] > 0 && P.Bagged() < P.BagMax(),Do(Hall::Pick,PC.Selected,I),true,17)];
			D->AddSlot().AutoHeight()[Push(bOut ? TEXT("Přestat vydávat na pás") : bFull ? TEXT("Dva sklady už na pás vydávají") : TEXT("Vydávat na pás"),bOut || !bFull,Do(Hall::Recipe,PC.Selected,bOut ? 0 : I))];
		}
		if (I >= Iron)
		{
			D->AddSlot().AutoHeight().Padding(0,14,0,5)[Text(TEXT("Přestat vyrábět, až jich bude"),15,CWhite)];
			D->AddSlot().AutoHeight()[Limits(I)];
		}
		for (const Recipe& R : Recipes) if (R.Out == I)
		{
			TSharedRef<SHorizontalBox> From = SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth()[Chip(R.A,FString::Printf(TEXT("%d×"),R.NA),46)];
			if (R.B) From->AddSlot().AutoWidth()[Chip(R.B,FString::Printf(TEXT("%d×"),R.NB),46)];
			From->AddSlot().AutoWidth()[Img(Pic::Of(R.Machine),46)];
			D->AddSlot().AutoHeight().Padding(0,16,0,2)[Text(TEXT("Vyrobíš z"),15,CWhite)];
			D->AddSlot().AutoHeight()[From];
		}
		TSharedRef<SWrapBox> Use = SNew(SWrapBox).UseAllottedSize(true);
		bool bUse = false;
		for (const Recipe& R : Recipes) if (R.A == I || (R.B && R.B == I)) { bUse = true; Use->AddSlot().Padding(0,0,8,0)[Img(R.Out,46)]; }
		if (bUse) { D->AddSlot().AutoHeight().Padding(0,12,0,2)[Text(TEXT("Hodí se na"),15,CWhite)]; D->AddSlot().AutoHeight()[Use]; }
	}
	return SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1)[Left]+SHorizontalBox::Slot().AutoWidth().Padding(16,0,0,0)[SNew(SBox).WidthOverride(332)[Plate(D,FMargin(20,14))]];
}

// ------------------------------------------------------------------ furnace and assembler

SW FFacBook::MachinePage()
{
	const Tile& T = P.Tiles[PC.Selected];
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().Padding(0,0,0,12)[Text(TEXT("Co má vyrábět?"),20,CWhite)];
	TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(0,0,12,12));
	int N = 0;
	for (int I=0; I<NumRecipes; ++I)
	{
		const Recipe& R = Recipes[I];
		if (R.Machine != T.K) continue;
		const bool bOn = T.Set == I+1;
		TSharedRef<SHorizontalBox> In = SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Chip(R.A,FString::Printf(TEXT("%d×"),R.NA),52)];
		if (R.B) In->AddSlot().AutoWidth().VAlign(VAlign_Center)[Chip(R.B,FString::Printf(TEXT("%d×"),R.NB),52)];
		Grid->AddSlot(N%2,N/2)[Press(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Img(R.Out,96)]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(14,0,0,0)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Text(FString::Printf(TEXT("%s  %d×"),Hall::ItemName[R.Out],P.Yield(R)),20,bOn ? CGold : CWhite)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0,2)[In]
				+ SVerticalBox::Slot().AutoHeight()[Text(P.Masters(R.Out) ? FString::Printf(TEXT("Kus za %lld Kč. Tvoje řemeslo, vyjde dvojnásobek"),Price[R.Out]) : FString::Printf(TEXT("Kus za %lld Kč"),Price[R.Out]),14,P.Masters(R.Out) ? CGood : CDim,"Regular")]
			],true,Do(Hall::Recipe,PC.Selected,I+1),Look(bOn),FMargin(14,8))];
		++N;
	}
	V->AddSlot().AutoHeight()[Grid];
	if (T.Set)
	{
		const Recipe& R = Recipes[T.Set-1];
		TSharedRef<SHorizontalBox> Now = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Chip(R.A,FString::Printf(TEXT("uvnitř %d"),T.A),48)];
		if (R.B) Now->AddSlot().AutoWidth().VAlign(VAlign_Center)[Chip(R.B,FString::Printf(TEXT("uvnitř %d"),T.B),48)];
		Now->AddSlot().AutoWidth().VAlign(VAlign_Center)[Chip(R.Out,FString::Printf(TEXT("hotovo %d"),T.Ready),48,CGold)];
		Now->AddSlot().AutoWidth().VAlign(VAlign_Center)[Push(TEXT("Vzít do batohu"),T.Ready > 0 && P.Bagged() < P.BagMax(),Do(Hall::Pick,PC.Selected),true)];
		Now->AddSlot().FillWidth(1)[SNew(SBox)];
		Now->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)[Text(FString::Printf(TEXT("Na skladě %d, přestat při"),P.Store[R.Out]),15,CDim,"Regular")];
		Now->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(310)[Limits(R.Out)]];
		V->AddSlot().AutoHeight().Padding(0,6,12,0)[Plate(Now,FMargin(14,10))];
		V->AddSlot().AutoHeight().Padding(0,10,0,0)[Text(FString(TEXT("Stav: "))+WhyText[T.State],16,T.State == Working ? CGood : T.State == Broken ? CRed : CGold)];
	}
	return V;
}

// ------------------------------------------------------------------ robots

SW FFacBook::Robots()
{
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	const bool bMax = int(P.Bots.size()) >= MaxBots;
	V->AddSlot().AutoHeight().Padding(0,0,0,14)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(FString::Printf(TEXT("Máš %d z %d robotů"),int(P.Bots.size()),MaxBots),20,CWhite)]
		+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(20,0)[Text(TEXT("Čím déle robot dělá totéž, tím je lepší."),15,CDim,"Regular")]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Push(bMax ? FString(TEXT("Víc jich nejde")) : TEXT("Koupit robota za ")+Money(P.BotCost()),!bMax && P.Cash >= P.BotCost(),Do(Hall::BuyBot,0),true,17)]
	];
	TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(0,0,12,12));
	int N = 0;
	auto Add = [&](SW In) { Grid->AddSlot(N%2,N/2)[Plate(In,FMargin(12,10))]; ++N; };
	auto Place = [&](int T) { return T < 0 ? Pic::Of(Seller) : P.Tiles[T].K ? Pic::Of(P.Tiles[T].K) : P.Ore[T] ? int32(P.Ore[T]) : Pic::Of(Chest); };
	for (int I=0; I<int(P.Bots.size()); ++I)
	{
		const Bot& B = P.Bots[I];
		const bool bPlace = B.Does == Dig || Plant::Carries(B.Does);
		AFacPC* Pc = &PC;
		auto Show = [Pc,I] { Pc->CloseMenu(); Pc->BuildKind = 0; Pc->PickBot = I; Pc->PickStage = 0; };
		// What it does, in pictures: from, goods, to.
		TSharedRef<SHorizontalBox> Way = SNew(SHorizontalBox);
		auto Say = [&](const FString& S, FLinearColor C) { Way->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Text(S,15,C,"Regular",true)]; };
		if (P.Rests(B)) Say(TEXT("Čeká, zásoby je dost. Limit změníš ve skladu."),CGold);
		else if (B.Does == Idle) Say(TEXT("Nic nedělá. Vyber mu dole práci."),CGold);
		else if (B.Does == Fix) Say(B.A >= 0 ? TEXT("Právě opravuje stroj") : TEXT("Hlídá stroje a sám je opraví"),CDim);
		else if (B.Does == Bore) Say(P.Marks.empty() ? TEXT("Čeká. Klikni v mapě hory (M), kam se má prokopat.") : *FString::Printf(TEXT("Razí chodbu, zbývá %d polí"),int(P.Marks.size())),P.Marks.empty() ? CGold : CDim);
		else if (B.Does == Make) Say(FString::Printf(TEXT("Staví, na co nebylo. V plánu %d"),int(P.Plans.size())),CDim);
		else if (B.A < 0) Way->AddSlot().AutoWidth().VAlign(VAlign_Center)[Push(TEXT("Ukázat, kde má pracovat"),true,Show,true)];
		else
		{
			Way->AddSlot().AutoWidth().VAlign(VAlign_Center)[Img(Place(B.A),50)];
			Way->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(6,0)[Text(TEXT("nosí do"),15,CDim,"Regular")];
			Way->AddSlot().AutoWidth().VAlign(VAlign_Center)[Img(Place(B.B),50)];
			if (B.Load) Way->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(12,0,0,0)[Chip(B.Load,FString::Printf(TEXT("%d×"),B.N),36)];
			Way->AddSlot().FillWidth(1)[SNew(SBox)];
			if (Plant::Carries(B.Does))
				Way->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0)[Press(B.What ? Chip(B.What,TEXT("jen tohle"),30) : Text(TEXT("Nosí cokoliv"),14,CWhite),true,Do(Hall::Assign,I,B.A,B.B,B.Does+NumJobs*((B.What+1)%NumItems)),&Btn(false),FMargin(10,5))];
			Way->AddSlot().AutoWidth().VAlign(VAlign_Center)[Push(TEXT("Jiné místo"),bPlace,Show,false,14)];
		}
		TSharedRef<SHorizontalBox> Jobs = SNew(SHorizontalBox);
		for (int J : { Dig, Carry, Haul, Bore, Fix, Make })
			Jobs->AddSlot().FillWidth(1).Padding(0,0,4,0)[Press(Text(JobName[J],14,B.Does == J ? CInk : CWhite,"BoldCondensed",false,ETextJustify::Center),true,[Pc,I,J,Show,bSame = B.Does == J]
			{
				if (bSame) return;
				// A digger or a carrier needs a place first; until then it only knows its trade.
				Pc->Do(Hall::Assign,I,-1,-1,J);
				if (J == Bore) Pc->OpenMenu(26); else if (J != Fix && J != Make) Show();
			},&Btn(B.Does == J),FMargin(3,6))];
		Add(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Plate(Img(Pic::Bot(B.Does),88),FMargin(6,2),Well())]
				+ SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)[Bar(B.Skill,CGood,10)]
				+ SVerticalBox::Slot().AutoHeight()[Text(FString::Printf(TEXT("umí %d %%"),int(B.Skill*100)),13,CDim,"Regular",false,ETextJustify::Center)]
			]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(14,0,0,0)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(56).VAlign(VAlign_Center)[Way]]
				+ SVerticalBox::Slot().AutoHeight().Padding(0,8,0,0)[Jobs]
			]);
	}
	// The drills stand still, but they are managed here too.
	for (int O=Stone; O<=Crystal; ++O)
	{
		int All = 0, Count[NumWhys] = {};
		for (int I=0; I<Wide*Factory::High; ++I) if (P.Tiles[I].K == Extractor && P.Ore[I] == O) { ++All; ++Count[P.Tiles[I].State]; }
		if (!All) continue;
		FString Info;
		for (int I=0; I<NumWhys; ++I) if (Count[I]) Info += (Info.IsEmpty() ? TEXT("") : TEXT(", "))+FString::Printf(TEXT("%d× %s"),Count[I],WhyText[I]);
		const bool bStop = Count[Off] < All;
		Add(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Plate(SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth()[Img(Pic::Of(Extractor),72)]+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[Img(O,40)],FMargin(6,2),Well())]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(14,0)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Text(FString::Printf(TEXT("%d× vrták, %.0f za minutu"),All,H.Rate[O]),17,CWhite)]
				+ SVerticalBox::Slot().AutoHeight()[Text(Info,14,Count[Broken] ? CRed : CDim,"Regular",true)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Push(bStop ? TEXT("Vypnout") : TEXT("Zapnout"),true,[Pc = &PC,O,bStop]
			{
				for (int I=0; I<Wide*Factory::High; ++I) if (const Plant& Q = Pc->MyHall()->P; Q.Tiles[I].K == Extractor && Q.Ore[I] == O) Pc->Do(Hall::Recipe,I,bStop);
			})]);
	}
	V->AddSlot().AutoHeight()[Grid];
	if (P.Bots.size() < 3)
	{
		// While there is room on the page: what each trade is good for.
		static const TCHAR* What[NumJobs] = { TEXT(""), TEXT("Kope ložisko a nosí, kam mu řekneš"), TEXT("Nosí zboží mezi stroji a skladem"), TEXT("Sám opravuje rozbité stroje"), TEXT("Pomalejší nosič, uveze třikrát víc"), TEXT("Postaví, na co jsi zrovna neměl"), TEXT("Prokope chodbu, kam klikneš v mapě") };
		V->AddSlot().AutoHeight().Padding(0,14,0,8)[Text(TEXT("Co robot umí"),20,CWhite)];
		TSharedRef<SHorizontalBox> L = SNew(SHorizontalBox);
		for (int J : { Bore, Dig, Carry, Haul, Fix, Make })
			L->AddSlot().FillWidth(1).Padding(0,0,12,0)[Plate(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Img(Pic::Bot(J),124)]
				+ SVerticalBox::Slot().AutoHeight()[Text(JobName[J],19,CWhite,"Bold",false,ETextJustify::Center)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0,4,0,6)[Text(What[J],15,CDim,"Regular",true,ETextJustify::Center)],FMargin(12,10))];
		V->AddSlot().AutoHeight()[L];
	}
	return V;
}

// ------------------------------------------------------------------ research

SW FFacBook::Research()
{
	static const TCHAR* Names[] = { TEXT("Ruce a batoh"), TEXT("Rychlejší pásy"), TEXT("Lepší vrtáky"), TEXT("Lepší stroje"), TEXT("Elektřina"), TEXT("Lepší roboti") };
	static const TCHAR* Effects[] = { TEXT("O 6 kusů větší batoh, 2. stupeň zvládne i žulu"), TEXT("Pásy jedou o 20 % rychleji"), TEXT("Vrtáky i razicí roboti o 25 % rychleji"), TEXT("Pece a montážní stroje o 25 % rychleji"), TEXT("Víc proudu zdarma i z generátorů"), TEXT("Rychlejší lety, práce a o 2 kusy víc nákladu") };
	static const int32 Pics[] = { Pic::Pickaxe, Pic::Of(Belt), Pic::Of(Extractor), Pic::Of(Assembler), Pic::Of(Generator), Pic::Bot(Carry) };
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(0,0,12,12));
	for (int I=0; I<NumTechs; ++I)
	{
		const int L = P.Techs[I];
		TSharedRef<SHorizontalBox> Pips = SNew(SHorizontalBox);
		for (int J=0; J<MaxTech; ++J) Pips->AddSlot().FillWidth(1).Padding(0,0,4,0)[Bar(J < L ? 1 : 0,CGood,14)];
		TSharedRef<SVerticalBox> C = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Plate(Img(Pics[I],96),FMargin(6),Well())]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(14,0,0,0)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Text(Names[I],20,CWhite)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0,2,0,8)[Text(Effects[I],14,CDim,"Regular",true)]
					+ SVerticalBox::Slot().AutoHeight()[Pips]
				]
			];
		if (L >= MaxTech) C->AddSlot().AutoHeight().Padding(0,14,0,4)[Text(TEXT("Hotovo, lepší už to nebude"),16,CGood)];
		else
		{
			const Need& D = TechGoods[L];
			const bool bGoods = P.Store[D.What] >= D.N, bCash = P.Cash >= TechCash[L];
			TSharedRef<SHorizontalBox> Pay = SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Chip(Pic::Coin,Money(TechCash[L]),40,bCash ? CWhite : CRed)];
			if (D.N) Pay->AddSlot().AutoWidth().VAlign(VAlign_Center)[Chip(D.What,FString::Printf(TEXT("%d / %d"),FMath::Min(P.Store[D.What],D.N),D.N),40,bGoods ? CWhite : CRed)];
			Pay->AddSlot().FillWidth(1)[SNew(SBox)];
			Pay->AddSlot().AutoWidth().VAlign(VAlign_Center)[Push(TEXT("Vylepšit"),bCash && bGoods,Do(Hall::Research,0,I),true,17)];
			C->AddSlot().AutoHeight().Padding(0,12,0,0)[Pay];
		}
		Grid->AddSlot(I%2,I/2)[Plate(C,FMargin(14,12))];
	}
	V->AddSlot().AutoHeight()[Grid];
	return V;
}

// ------------------------------------------------------------------ trade

SW FFacBook::Trade()
{
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	if (!Pal) { V->AddSlot().AutoHeight().Padding(0,60)[Text(TEXT("Obchoduje se jen ve hře 1 na 1. Tady si s kámošem prodáváte zboží a smlouváte o cenách."),20,CDim,"Regular",true,ETextJustify::Center)]; return V; }
	AFacPC* Pc = &PC;
	auto Send = [Pc](int What, int Id) { return [Pc,What,Id] { Pc->ServerTrade(What,Id,{}); }; };
	auto Word = [&](const FString& S) { return Text(S,16,CDim,"Regular"); };
	const auto Mine = P.Needs(2,false);
	auto Needed = [&](Item Pay, int N, int Minutes) { return Pay && P.Store[Pay]-N*FMath::Max(1,Minutes) < Mine[Pay]; };
	auto Card = [&](SW Give, SW Get, const FString& Note, FLinearColor NoteCol, TArray<SW> Buttons)
	{
		TSharedRef<SHorizontalBox> L = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)[Word(TEXT("Dáš"))]+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Give]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8,0,10,0)[Word(TEXT("dostaneš"))]+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Get]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(8,0)[Text(Note,14,NoteCol,"Regular",true)];
		for (const SW& B : Buttons) L->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(6,0,0,0)[B];
		V->AddSlot().AutoHeight().Padding(0,0,0,8)[Plate(L,FMargin(14,8))];
	};
	const Joint& J = G.M.Help;
	if (J.What)
		V->AddSlot().AutoHeight().Padding(0,0,0,8)[Plate(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Chip(J.What,FString::Printf(TEXT("%d / %d"),J.Have[0]+J.Have[1],J.N),52,CRed)]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(FString::Printf(TEXT("Zával! Sežeňte to společně, zbývá %s. Ty jsi dal %d, kámoš %d. Odměna %s se dělí podle přínosu."),*Clock(J.Left),J.Have[Who],J.Have[1-Who],*Money(J.Pay)),16,CWhite,"Regular",true)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Push(TEXT("Poslat ze skladu"),P.Store[J.What] > 0,Send(5,0),true)],FMargin(14,8))];
	for (const Offer& O : G.M.Offers)
	{
		const FString Kd = O.Minutes ? FString::Printf(TEXT("Každou minutu, %d minut. "),O.Minutes) : FString();
		if (O.From == Who) { Card(Side(O.Give,O.GiveN,O.GiveCash),Side(O.Want,O.WantN,O.WantCash),Kd+TEXT("Čeká na kámoše"),CDim,{ Push(TEXT("Zrušit"),true,Send(2,O.Id)) }); continue; }
		const bool bNeed = Needed(O.Want,O.WantN,O.Minutes);
		const int64 In = Price[O.Give]*O.GiveN+O.GiveCash, Out = Price[O.Want]*O.WantN+O.WantCash;
		Card(Side(O.Want,O.WantN,O.WantCash),Side(O.Give,O.GiveN,O.GiveCash),Kd+(bNeed ? FString::Printf(TEXT("Pozor, %s budeš sám potřebovat!"),Hall::ItemName[O.Want]) : FString::Printf(TEXT("Běžná cena: dáš za %s, dostaneš za %s"),*Money(Out),*Money(In))),bNeed ? CRed : CDim,
			{ Push(TEXT("Přijmout"),O.Minutes || (P.Store[O.Want] >= O.WantN && P.Cash >= O.WantCash),Send(1,O.Id),true),
			  Push(TEXT("Smlouvat"),true,[Pc,O] { Pc->Draft = O; std::swap(Pc->Draft.Give,Pc->Draft.Want); std::swap(Pc->Draft.GiveN,Pc->Draft.WantN); std::swap(Pc->Draft.GiveCash,Pc->Draft.WantCash); Pc->DraftFor = O.Id; }),
			  Push(TEXT("Odmítnout"),true,Send(2,O.Id)) });
	}
	for (const Deal& D : G.M.Deals)
	{
		const Offer& O = D.O;
		const bool bMine = O.From == Who;
		Card(bMine ? Side(O.Give,O.GiveN,O.GiveCash) : Side(O.Want,O.WantN,O.WantCash),bMine ? Side(O.Want,O.WantN,O.WantCash) : Side(O.Give,O.GiveN,O.GiveCash),
			FString::Printf(TEXT("Smlouva. Další předání za %s, zbývá jich %d, nesplněno %d ze 3"),*Clock(D.T),D.Left,D.Missed),CGood,{ Push(TEXT("Ukončit"),true,Send(4,O.Id)) });
	}
	const bool bOpen = std::any_of(G.M.Offers.begin(),G.M.Offers.end(),[&](const Offer& O) { return O.Id == Pc->DraftFor; });
	if (Pc->DraftFor && !bOpen) Pc->DraftFor = 0;
	if (!Pc->DraftFor && !P.Out())
		for (const Offer& O : Market::Tips(Pair{ { &G.Hall(0)->P, &G.Hall(1)->P } },Who))
		{
			const Item What = O.Want ? O.Want : O.Give;
			// Already on the table: do not offer the same thing twice.
			if (std::any_of(G.M.Offers.begin(),G.M.Offers.end(),[&](const Offer& X) { return X.Want == What || X.Give == What; })) continue;
			Card(Side(O.Give,O.GiveN,O.GiveCash),Side(O.Want,O.WantN,O.WantCash),O.Want ? TEXT("Tip: chce to tvůj štít a kámošovi to přebývá") : TEXT("Tip: chce to kámošův štít a tobě to přebývá"),CGood,
				{ Push(TEXT("Nabídnout"),true,[Pc,O] { Pc->ServerTrade(0,0,{ int32(O.Give), O.GiveN, int32(O.GiveCash), int32(O.Want), O.WantN, int32(O.WantCash), 0 }); },true),
				  Push(TEXT("Upravit"),true,[Pc,O] { Pc->Draft = O; Pc->DraftFor = 0; }) });
		}

	// Two trays: what I put on the table and what I want for it.
	const Offer& X = PC.Draft;
	auto Tray = [&](bool bGive) -> SW
	{
		const Item What = bGive ? X.Give : X.Want;
		const int N = bGive ? X.GiveN : X.WantN;
		const int64 Cash = bGive ? X.GiveCash : X.WantCash;
		const Plant& From = bGive ? P : *Pal;
		TSharedRef<SUniformGridPanel> Pick = SNew(SUniformGridPanel).SlotPadding(FMargin(0,0,5,5));
		for (int I=1; I<NumItems; ++I)
			Pick->AddSlot((I-1)%8,(I-1)/8)[Drawer(I,From.Store[I],What == I,[Pc,I,bGive]
			{
				Item& W = bGive ? Pc->Draft.Give : Pc->Draft.Want; int& C = bGive ? Pc->Draft.GiveN : Pc->Draft.WantN;
				if (W == I) { W = None; C = 0; } else { W = Item(I); if (!C) C = 10; }
			},76,false)];
		auto Stepper = [&](int32 Id, const FString& S, bool bOk, bool bCash, int Small, int Big) -> SW
		{
			TSharedRef<SHorizontalBox> L = SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Chip(Id,S,56,bOk ? CWhite : CDim)];
			for (int V2 : { -Big, -Small, Small, Big })
				L->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4,0,0,0)[SNew(SBox).WidthOverride(58)[Press(Text(FString::Printf(TEXT("%+d"),V2),15,bOk ? CWhite : CDim,"BoldCondensed",false,ETextJustify::Center),bOk,[Pc,V2,bGive,bCash]
				{
					if (bCash) { int64& C = bGive ? Pc->Draft.GiveCash : Pc->Draft.WantCash; C = FMath::Clamp<int64>(C+V2,0,1000000); }
					else { int& C = bGive ? Pc->Draft.GiveN : Pc->Draft.WantN; C = FMath::Clamp(C+V2,1,999); }
				},&Btn(false),FMargin(2,7))]];
			return L;
		};
		return Plate(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0,0,0,8)[Text(bGive ? TEXT("Dávám ze svého skladu") : TEXT("Chci od kámoše"),19,CWhite)]
			+ SVerticalBox::Slot().AutoHeight()[Pick]
			+ SVerticalBox::Slot().AutoHeight().Padding(0,6,0,2)[Stepper(What ? int32(What) : Pic::Of(Chest),What ? FString::Printf(TEXT("%d×"),N) : FString(TEXT("vyber zboží")),What != None,false,1,10)]
			+ SVerticalBox::Slot().AutoHeight()[Stepper(Pic::Coin,Money(Cash),true,true,10,100)],FMargin(16,12));
	};
	V->AddSlot().AutoHeight().Padding(0,4,0,10)[SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,14,0)[Tray(true)]+SHorizontalBox::Slot().FillWidth(1)[Tray(false)]];
	const bool bFull = (X.GiveN || X.GiveCash) && (X.WantN || X.WantCash), bHave = X.Minutes || (P.Store[X.Give] >= X.GiveN && P.Cash >= X.GiveCash);
	const int64 In = Price[X.Want]*X.WantN+X.WantCash, Out = Price[X.Give]*X.GiveN+X.GiveCash;
	const bool bNeed = bFull && Needed(X.Give,X.GiveN,X.Minutes);
	TSharedRef<SHorizontalBox> End = SNew(SHorizontalBox);
	for (int M : { 0, 5, 15 })
		End->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,5,0)[Press(Text(M ? FString::Printf(TEXT("Každou minutu, %d min"),M) : FString(TEXT("Jednou")),14,X.Minutes == M ? CInk : CWhite,"Bold"),true,[Pc,M] { Pc->Draft.Minutes = M; },&Btn(X.Minutes == M),FMargin(12,8))];
	End->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(14,0)[Text(!bFull ? FString(TEXT("Vyber, co dáváš a co za to chceš.")) : !bHave ? FString(TEXT("Tolik toho nemáš.")) : bNeed ? FString::Printf(TEXT("Pozor, %s budeš sám potřebovat!"),Hall::ItemName[X.Give]) : FString::Printf(TEXT("Běžná cena: dáš za %s, dostaneš za %s"),*Money(Out),*Money(In)),15,bNeed || (bFull && !bHave) ? CRed : CDim,"Regular",true)];
	if (Pc->DraftFor) End->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0)[Push(TEXT("Nechat být"),true,[Pc] { Pc->Draft = Offer(); Pc->DraftFor = 0; })];
	End->AddSlot().AutoWidth().VAlign(VAlign_Center)[Push(Pc->DraftFor ? TEXT("Poslat protinabídku") : TEXT("Poslat nabídku"),bFull && bHave,[Pc]
	{
		const Offer& D = Pc->Draft;
		Pc->ServerTrade(Pc->DraftFor ? 3 : 0,Pc->DraftFor,{ int32(D.Give), D.GiveN, int32(D.GiveCash), int32(D.Want), D.WantN, int32(D.WantCash), D.Minutes });
		Pc->Draft = Offer(); Pc->DraftFor = 0;
	},true,17)];
	V->AddSlot().AutoHeight()[End];
	return V;
}

SW FFacBook::Traits(float Size)
{
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	for (int N=0; N<2; ++N)
	{
		const Trait T = Trait(P.TraitAt(N));
		V->AddSlot().AutoHeight().Padding(0,0,0,N ? 0 : 10)[SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Img(TraitPic(P,T),Size)]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(10,0,0,0)[SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Text(TraitName[T],16,CGold)]
				+ SVerticalBox::Slot().AutoHeight()[Text(TraitText(P,T),14,CDim,"Regular",true)]]];
	}
	return V;
}

SW FFacBook::Taken(const Plant& Of, float Size)
{
	TSharedRef<SWrapBox> W = SNew(SWrapBox).UseAllottedSize(true);
	for (int I=0; I<NumCards; ++I) if (Of.Got(Perk(I)))
		W->AddSlot().Padding(0,0,18,8)[SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[Img(CardPic(Perk(I)),Size)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6,0,0,0)[Text(CardName[I],15,CWhite)]];
	if (!Of.Perks) W->AddSlot()[Text(TEXT("Zatím žádná"),15,CDim,"Regular")];
	return W;
}

SW FFacBook::Cards()
{
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	const bool bPick = P.Owed() && !P.Out(), bMore = P.Picks < Draws && !P.Out();
	V->AddSlot().AutoHeight()[Text(bPick ? FString(TEXT("Vyber si jednu kartu")) : bMore ? FString::Printf(TEXT("Tyhle karty dostaneš po vrstvě %d"),P.Picks+1) : FString(TEXT("Všechny karty jsou rozebrané")),28,bPick ? CGold : CWhite)];
	if (bMore)
	{
		V->AddSlot().AutoHeight().Padding(0,4,0,16)[Text(TEXT("Platí do konce závodu. Kámoš vybírá ze stejných tří."),16,CDim,"Regular",true)];
		TSharedRef<SHorizontalBox> Three = SNew(SHorizontalBox);
		for (int K=0; K<3; ++K)
		{
			const Perk C = P.CardAt(P.Picks,K);
			Three->AddSlot().FillWidth(1).Padding(0,0,K < 2 ? 18 : 0,0)[Press(SNew(SBox).HeightOverride(380)[SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,16,0,12)[Img(CardPic(C),170,bPick ? 1.f : .6f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(6,0)[Plate(Text(CardName[C],23,CInk,"Bold",false,ETextJustify::Center),FMargin(8,6),Paper())]
				+ SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center).Padding(18,8)[Text(CardText(P,C),18,CWhite,"Regular",true,ETextJustify::Center)]]
				,bPick,Do(Hall::Choose,0,K),Look(bPick),FMargin(10,8))];
		}
		V->AddSlot().AutoHeight()[Three];
	}
	V->AddSlot().AutoHeight().Padding(0,22,0,8)[Text(TEXT("Tvoje karty"),19,CWhite)];
	V->AddSlot().AutoHeight()[Taken(P,48)];
	if (Pal)
	{
		V->AddSlot().AutoHeight().Padding(0,12,0,8)[Text(TEXT("Karty kámoše"),19,CWhite)];
		V->AddSlot().AutoHeight()[Taken(*Pal,48)];
	}
	return V;
}

SW FFacBook::Page()
{
	switch (PC.MenuKind)
	{
	case 20: return Overview();
	case 21: return Robots();
	case 22: return Research();
	case 23: return Trade();
	case 24: return Store();
	case 26: return Map();
	case 27: return Cards();
	default: break;
	}
	if (!Plant::Inside(PC.Selected)) return SNew(SBox);
	const Kind K = P.Tiles[PC.Selected].K;
	return K == Furnace || K == Assembler ? MachinePage() : Store();
}
