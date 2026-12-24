#include "FacMenu.h"
#include "CanvasItem.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScrollBox.h"

using namespace Factory;
using namespace Ui;

static FLinearColor OnScreen(uint32 C, float A = 1) { return Hex(C,A); }
static const FLinearColor Mint = OnScreen(0xB4E39A), Gold = OnScreen(0xF6B626), White = OnScreen(0xF6F0E0), Dim = OnScreen(0xA9BDB6), Bad = OnScreen(0xFF7A58);
static FString Goods(Item What, int N) { return N ? FString::Printf(TEXT("%d× %s"),N,Hall::ItemName[What]) : FString(); }
static FString Money(int64 V) { return Kop::Num(V)+TEXT(" Kč"); }
static FString Clock(float S) { return FString::Printf(TEXT("%d:%02d"),int(S)/60,int(S)%60); }
// The number of pieces depends on the cards of the player.
static FString RecipeText(const Recipe& R, const Plant& P) { return Goods(R.A,R.NA)+(R.B ? TEXT(" + ")+Goods(R.B,R.NB) : FString())+TEXT("  =  ")+Goods(R.Out,P.Yield(R)); }
static const TCHAR* const* WhyText = FFacBook::WhyText;

// What the adviser says at the bottom of the screen.
static FString AdviceText(const Advice& A, const Plant* Pal, const Plant& Mine)
{
	const TCHAR* I = Hall::ItemName[A.I];
	const bool bPal = Pal && Pal->Masters(A.I);
	switch (A.What)
	{
	case HintFix: return TEXT("Rozbil se stroj. Dojdi k němu a stiskni  [E],  nebo si pod  [B]  pořiď opraváře.");
	case HintCoal: return TEXT("Generátoru došlo uhlí. Dones mu ho, nebo tam pošli robota  [B].");
	case HintPower: return TEXT("Málo proudu, všechno jede pomalu. Postav generátor  [9]  a voz do něj uhlí.");
	case HintSet: return TEXT("Jeden stroj neví, co má vyrábět. Dojdi k němu, stiskni  [E]  a vyber.");
	case HintChest: return TEXT("Postav sklad  [5]  a veď do něj, co vyrobíš. Berou si z něj stroje, roboti i ty.");
	case HintCarry: return FString::Printf(TEXT("Štít chce: %s. Na skladě už to máš, dones to tam nebo natáhni pás."),I);
	case HintDrill: return FString::Printf(TEXT("Chybí: %s. Polož na ložisko vrták  [2]  a veď ho do skladu.%s"),I,A.I == Stone ? TEXT(" Kámen máš i z každé vykopané skály.") : TEXT(""));
	case HintBlast: return FString::Printf(TEXT("%s je za skálou. Nálož už máš, dojdi ke skále a stiskni  [E]."),I);
	case HintMake: return FString::Printf(TEXT("Chybí: %s. "),I)+(bPal ? TEXT("Kámoš to umí levněji, zkus obchod  [T].  Nebo postav vlastní stroj.") : Plant::MakerOf(A.I) == Furnace ? TEXT("Postav pec  [3],  vyber to pod  [E]  a výstup veď do skladu.") : TEXT("Postav montáž  [4],  vyber to pod  [E]  a výstup veď do skladu."));
	case HintFeed: return FString::Printf(TEXT("Stroj stojí (%s). Dones do něj: %s. Na skladě to máš, umí to i nosič  [B]."),I,Hall::ItemName[A.With]);
	case HintRobot: return TEXT("Máš na robota! Pod  [B]  ho kup a nech ho nosit věci místo sebe.");
	case HintTech: return TEXT("Máš na vylepšení. Stiskni  [Tab]  a vyber Výzkum.");
	case HintMore: return FString::Printf(TEXT("Všechno běží. Nejvíc chybí: %s. Přidej na to stroj nebo vrták."),I);
	case HintSeek:
	{
		static const TCHAR* Ways[] = { TEXT("doprava"), TEXT("doprava dolů"), TEXT("dolů"), TEXT("doleva dolů"), TEXT("doleva"), TEXT("doleva nahoru"), TEXT("nahoru"), TEXT("doprava nahoru") };
		const int W = Mine.Toward(A.I);
		return FString::Printf(TEXT("Chybí: %s. Je ještě schovaná ve skále. Na mapě  [M]  se prokopej %s."),I,W < 0 ? TEXT("dál") : Ways[W]);
	}
	case HintTurn: return FString::Printf(TEXT("Všechno jde do výkupu: %s. Dej do linky rozdělovač  [6]  a kus pošli do skladu."),I);
	default: return FString();
	}
}

// ------------------------------------------------------------------ windows

TSharedRef<SWidget> AFacPC::BuildMenu(int32 Kind)
{
	if (Kind == 2) return FacPause();
	if (Kind < 20) return AKopPC::BuildMenu(Kind);
	Seen = 0;
	TWeakObjectPtr<AFacPC> Self = this;
	TSharedRef<SHorizontalBox> Top = SNew(SHorizontalBox);
	const AKopHall* H = MyHall();
	if (Kind == 25 && H && Plant::Inside(Selected))
	{
		const int K = H->P.Tiles[Selected].K;
		Top->AddSlot().AutoWidth().Padding(0,0,12,0)[SNew(SBox).WidthOverride(58).HeightOverride(58)[SNew(SImage).Image(Pic::Brush(Pic::Of(Factory::Kind(K)),58))]];
		Top->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Txt(Hall::KindName[K],28,CWhite)];
	}
	else
	{
		// The open tab is a paper label, the others are pressed into the cabinet.
		static const FButtonStyle Open = MakeBtn(CPaper,CPaper,0,2.f), Shut = MakeBtn(Hex(0x16302F),Hex(0x16302F),0,2.f);
		const TCHAR* Tabs[] = { TEXT("Přehled"), TEXT("Roboti"), TEXT("Výzkum"), TEXT("Obchod"), TEXT("Sklad"), TEXT(""), TEXT("Hora"), TEXT("Karty") };
		const TCHAR* Keys[] = { TEXT("Tab"), TEXT("B"), TEXT(""), TEXT("T"), TEXT("I"), TEXT(""), TEXT("M"), TEXT("K") };
		const int Order[] = { 0, 6, 7, 4, 1, 2, 3 };
		for (int I : Order)
		{
			const bool bOn = Kind == 20+I;
			Top->AddSlot().AutoWidth().Padding(0,0,6,0)
			[
				SNew(SButton).IsFocusable(false).ButtonStyle(bOn ? &Open : &Shut).ContentPadding(FMargin(15,10)).VAlign(VAlign_Center).OnClicked_Lambda([Self,I] { if (Self.IsValid()) Self->OpenMenu(20+I); return FReply::Handled(); })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(FText::FromString(Tabs[I])).Font(Face(18)).ColorAndOpacity(bOn ? CInk : CWhite)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(*Keys[I] ? 9 : 0,0,0,0)[SNew(STextBlock).Text(FText::FromString(Keys[I])).Font(Face(13,"Regular")).ColorAndOpacity(bOn ? Hex(0x6A6552) : CDim)]
				]
			];
		}
		Top->AddSlot().FillWidth(1)[SNew(SBox)];
	}
	Top->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(44).HeightOverride(44)[SNew(SImage).Image(Pic::Brush(Pic::Coin,44))]];
	Top->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8,0,22,0)
	[
		SNew(STextBlock).Font(Face(28,"BoldCondensed")).ColorAndOpacity(CGold).Text_Lambda([Self] { const AKopHall* M = Self.IsValid() ? Self->MyHall() : nullptr; return FText::FromString(M ? Money(M->P.Cash) : FString()); })
	];
	Top->AddSlot().AutoWidth().VAlign(VAlign_Center)[Button(TEXT("Zavřít  E"),[Self] { if (Self.IsValid()) Self->CloseMenu(); },false,14)];
	static const FSlateColorBrush Shade(FLinearColor(0,0,0,.45f));
	return SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SBorder).BorderImage(&Shade)]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			// One size for all pages, so nothing jumps when changing tabs.
			SNew(SBox).WidthOverride(1420).HeightOverride(870)
			[
				SNew(SBorder).BorderImage(Card()).Padding(FMargin(26,20))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0,0,0,18)[Top]
					+ SVerticalBox::Slot().FillHeight(1)[SAssignNew(Content,SScrollBox)]
				]
			]
		];
}
TSharedRef<SWidget> AFacPC::FacPause()
{
	const AFacState* G = AFacState::Get(this);
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	const bool bSolo = G && G->bSolo;
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().Padding(0,0,0,12)[Txt(TEXT("Pauza na svačinu"),28,CGold)];
	if (HasAuthority() && GI && !bSolo)
	{
		const FString Code = GI->bLan ? FString() : GI->MyCode();
		V->AddSlot().AutoHeight()[Txt(Code.IsEmpty() ? TEXT("Kámoš zadá v menu jednu z těchto adres:") : TEXT("Kámoš zadá v menu tenhle kód:"),13,CDim,false)];
		V->AddSlot().AutoHeight().Padding(0,2,0,6)[Txt(Code.IsEmpty() ? MyIPs() : Code,Code.IsEmpty() ? 15 : 28,CWhite)];
		if (!Code.IsEmpty()) V->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0,0,0,12)[Button(TEXT("Zkopírovat kód"),[Code] { FPlatformApplicationMisc::ClipboardCopy(*Code); },false,13)];
	}
	V->AddSlot().AutoHeight()[Txt(TEXT("Jak se hraje"),14,CGold)];
	V->AddSlot().AutoHeight().Padding(0,4,0,14)[Txt(
		TEXT("Cíl: krmit razicí štít. Prorazí 7 vrstev, po každé popojede, chce jiné zboží a ty si vybereš kartu  [K]. Kdo je první venku, vyhrál.\n")
		TEXT("Začínáš v malé jeskyni a prokopáváš se, kam chceš. Oba máte stejnou horu i stejné karty na výběr, příště bude hora jiná. Čím dál, tím bohatší ložiska a schované nálezy.\n\n")
		TEXT("Levé tlačítko   kopat rudu i skálu, nebo stavět. Dopravník táhni myší.\n")
		TEXT("M   mapa hory, kliknutím pošleš razicí roboty      F   sonda, ukáže směr k nálezu      pravé na skálu   označit ji robotům\n")
		TEXT("1 až 9   vybrat stavbu      R nebo kolečko   otočit      pravé tlačítko nebo X   zbourat, vrátí se celá cena\n")
		TEXT("E   prodat, vložit z batohu, nastavit stroj, opravit, odstřelit skálu\n")
		TEXT("Tab   přehled      I   sklad a batoh      B   roboti      T   obchod s kámošem      Q   přestat stavět"),14,CWhite,false)];
	V->AddSlot().AutoHeight().Padding(0,0,0,8)[Button(TEXT("Zpátky do práce"),[this] { CloseMenu(); },true)];
	const int Loud = FMath::RoundToInt(Kop::Loud()*100);
	V->AddSlot().AutoHeight().Padding(0,0,0,8)[Button(Loud ? FString::Printf(TEXT("Zvuk: %d %%   (kliknutím ztlumíš)"),Loud) : FString(TEXT("Zvuk: vypnutý   (kliknutím zapneš)")),[this,Loud] { Kop::SetLoud(Loud > 75 ? .7f : Loud > 50 ? .4f : Loud > 25 ? .2f : Loud > 0 ? 0.f : 1.f); OpenMenu(2); })];
	V->AddSlot().AutoHeight().Padding(0,0,0,8)[Button(Kop::Advise() ? TEXT("Rádce dole na obrazovce: zapnutý") : TEXT("Rádce dole na obrazovce: vypnutý"),[this] { Kop::SetAdvise(!Kop::Advise()); OpenMenu(2); })];
	V->AddSlot().AutoHeight().Padding(0,0,0,8)[Button(Kop::Pretty() ? TEXT("Grafika: hezká   (kliknutím zrychlíš)") : TEXT("Grafika: rychlá   (kliknutím zkrášlíš)"),[this] { Kop::SetPretty(!Kop::Pretty()); OpenMenu(2); })];
	const bool bAsked = G && Me() && (G->Votes & 1<<Me()->Side);
	V->AddSlot().AutoHeight().Padding(0,0,0,8)[Button(bSolo ? TEXT("Začít úplně znovu") : bAsked ? TEXT("Zrušit návrh nové hry") : TEXT("Navrhnout novou hru (musí potvrdit oba)"),[this] { ServerTrade(6,0,{}); CloseMenu(); })];
	if (bSolo) V->AddSlot().AutoHeight().Padding(0,0,0,8)[Button(TEXT("Stejná hora znovu, na čas"),[this] { ServerTrade(7,0,{}); CloseMenu(); })];
	V->AddSlot().AutoHeight()[Button(HasAuthority() ? TEXT("Uložit a odejít do menu") : TEXT("Odpojit se"),[this] { Leave(); })];
	return SNew(SOverlay)+SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(820)[SNew(SBorder).BorderImage(Card()).Padding(FMargin(32,26))[V]]];
}

void AFacPC::PlayerTick(float Dt)
{
	APlayerController::PlayerTick(Dt);
	AFacChar* C = Me();
	AKopHall* H = MyHall();
	if (C && H)
	{
		if (!Menu.IsValid()) Walk(C);
		else if (MenuKind >= 20)
		{
			if (MenuKind == 25 && (!Near(Selected,700) || !H->P.Tiles[Selected].K)) CloseMenu();
			else if ((Look -= Dt) <= 0 && Content.IsValid())
			{
				Look = .1f;
				const AFacState* G = AFacState::Get(this);
				if (!G || !G->Hall(1-C->Side)) return;
				FFacBook Book(*this,*G,*H);
				const TSharedRef<SWidget> Page = Book.Page();
				if (Book.Stamp != Seen)
				{
					// Redrawing keeps the place on the page.
					const float At = Seen ? Content->GetScrollOffset() : 0;
					Seen = Book.Stamp;
					Content->ClearChildren();
					Content->AddSlot()[Page];
					Content->SetScrollOffset(At);
				}
			}
		}		Drag();
		const int I = BuildKind && !Menu.IsValid() ? C->Aimed(1200) : -1;
		H->Ghost(I,BuildKind,Dir,CanBuild(I));
		News();
		Watch(Dt);
	}
	FacBot(Dt);
}

// ------------------------------------------------------------------ picture over the world

void AFacHUD::Img(int32 Id, float X, float Y, float Size, float Alpha)
{
	UTexture2D* T = Pic::Tex(Id,Size);
	if (!T || !T->GetResource()) return;
	FCanvasTileItem I(FVector2D(X,Y),T->GetResource(),FVector2D(Size,Size),FLinearColor(1,1,1,Alpha));
	I.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(I);
}

// An enamel plate; the chosen one has a yellow frame.
void AFacHUD::Plate(float X, float Y, float W, float H, bool bOn)
{
	const float E = (bOn ? 3 : 2)*U;
	Panel(X-E,Y-E,W+2*E,H+2*E,bOn ? Gold : OnScreen(0x0A1413,.75f));
	Panel(X,Y,W,H,bOn ? OnScreen(0x2C4F4B) : OnScreen(0x1B3535,.9f));
}

void AFacHUD::DrawHUD()
{
	AHUD::DrawHUD();
	AFacPC* PC = Cast<AFacPC>(GetOwningPlayerController());
	AFacChar* C = PC ? PC->Me() : nullptr;
	const AFacState* G = AFacState::Get(this);
	const AKopHall* H = PC ? PC->MyHall() : nullptr;
	if (!Canvas || !C || !G || !H || PC->MenuKind == 2) return;
	const float SX = Canvas->SizeX, SY = Canvas->SizeY, Mid = SX*.5f;
	U = FMath::Min(SY/960.f,SX/1350.f);
	const FLinearColor Track = OnScreen(0x0B1716);
	const Plant& P = H->P;
	if (!PC->MenuKind)
	{
		// Left: what the shield wants.
		int Lines = 0;
		if (!P.Out()) for (const Need& N : P.Asks(P.Phase)) Lines += N.N > 0;
		Plate(24*U,24*U,350*U,(50+68*Lines)*U);
		Text(P.Out() ? FString(TEXT("Cesta ven je volná!")) : FString::Printf(TEXT("Vrstva %d ze %d: %s"),P.Phase+1,Phases,Hall::LayerName[P.Phase]),40*U,34*U,19,Gold);
		if (!P.Out()) for (int I=0; I<Lines; ++I)
		{
			const Need& N = P.Asks(P.Phase)[I];
			const float Y = (66+68*I)*U, Part = float(P.Given[I])/N.N;
			Img(N.What,34*U,Y,60*U);
			Text(Hall::ItemName[N.What],104*U,Y+8*U,18,Part >= 1 ? Mint : White);
			Text(FString::Printf(TEXT("%d / %d"),P.Given[I],N.N),358*U,Y+8*U,18,Part >= 1 ? Mint : White,1);
			Panel(104*U,Y+36*U,254*U,10*U,Track);
			Panel(104*U,Y+36*U,254*U*Part,10*U,Part >= 1 ? Mint : Gold);
		}
		// Right: money and electricity, and the goods in the store as pictures.
		TArray<int> Has;
		for (int I=1; I<NumItems; ++I) if (P.Store[I]) Has.Add(I);
		const int Rows = (Has.Num()+3)/4;
		const float Rx = SX-324*U;
		Plate(Rx,24*U,300*U,(Rows ? 112+72*Rows : 104)*U);
		Img(Pic::Coin,Rx+10*U,30*U,44*U);
		Text(Money(P.Cash),Rx+60*U,34*U,27,Gold);
		const bool bWeak = P.Demand > P.Supply;
		Img(Pic::Bulb,Rx+14*U,78*U,36*U);
		Panel(Rx+60*U,90*U,130*U,12*U,Track);
		Panel(Rx+60*U,90*U,130*U*FMath::Clamp(P.Supply > 0 ? P.Demand/P.Supply : 1.f,0.f,1.f),12*U,bWeak ? Bad : Mint);
		Text(FString::Printf(TEXT("%.0f / %.0f"),P.Demand,P.Supply),Rx+286*U,85*U,18,bWeak ? Bad : White,1);
		for (int I=0; I<Has.Num(); ++I)
		{
			const float X = Rx+(10+71*(I%4))*U, Y = (130+72*(I/4))*U;
			Panel(X,Y,67*U,66*U,Track);
			Img(Has[I],X+9*U,Y+1*U,48*U);
			Text(FString::FromInt(P.Store[Has[I]]),X+63*U,Y+43*U,17,P.Enough(Item(Has[I])) ? Gold : White,1);
		}
		// Bottom left: the bag, drawn as slots.
		{
			TArray<int> Bag;
			for (int I=1; I<NumItems; ++I) if (P.Bag[I]) Bag.Add(I);
			const int Slots = FMath::Max(3,Bag.Num());
			const bool bFullBag = P.Bagged() >= P.BagMax();
			const float Y = SY-(Slots > 4 ? 190 : 108)*U;
			Text(FString::Printf(TEXT("Batoh  %d / %d"),P.Bagged(),P.BagMax()),24*U,Y-28*U,18,bFullBag ? Gold : White);
			for (int I=0; I<Slots && I<8; ++I)
			{
				const float X = (24+82*(I%4))*U, Yy = Y+82*(I/4)*U;
				Plate(X,Yy,74*U,74*U);
				if (I >= Bag.Num()) continue;
				Img(Bag[I],X+9*U,Yy+4*U,56*U);
				Text(FString::FromInt(P.Bag[Bag[I]]),X+68*U,Yy+50*U,18,White,1);
			}
		}
		// Middle: a cut through the mountain, my cutter and the rival on their way out.
		const float Mx = Mid-250*U, Mw = 500*U;
		static const uint32 Soil[Phases] = { 0x7A5638, 0x3F7A62, 0xA58A5E, 0x7A559C, 0x6FA3B8, 0x9C3B3B, 0xC9D3D6 };
		const bool bRival = !G->bSolo && G->Hall(1-C->Side);
		Plate(Mx,24*U,Mw,(bRival ? 62 : 34)*U);
		for (int I=0; I<Phases; ++I) Panel(Mx+Mw*I/Phases,24*U,Mw/Phases-1.5f*U,(bRival ? 62 : 34)*U,OnScreen(Soil[I]));
		auto Lane = [&](float Part, float Y, int32 Id)
		{
			Panel(Mx,Y+5*U,Mw*Part,18*U,OnScreen(0x0A1211));
			Img(Id,Mx+(Mw-28*U)*Part,Y,28*U);
		};
		Lane(P.Progress(),27*U,Pic::Cutter);
		float Y = 68*U;
		if (bRival)
		{
			const float A = P.Progress(), B = G->Hall(1-C->Side)->P.Progress();
			Lane(B,56*U,Pic::Bot(Fix));
			Text(A == B ? TEXT("Vyrovnáno") : A > B ? TEXT("Vedeš") : TEXT("Kámoš vede"),Mx,92*U,17,A >= B ? Mint : Gold);
			Text(Clock(G->Seconds),Mx+Mw,92*U,17,Dim,1);
			Y = 120*U;
		}
		else
		{
			// Alone it is a race against the own record.
			const float Goal = P.Out() ? 0 : AFacPC::Best()[MLayer1+P.Phase];
			Text(Clock(P.Time),Mx+Mw,64*U,17,Dim,1);
			if (Goal > 0) Text(FString::Printf(TEXT("Rekord na této vrstvě  %s"),*Clock(Goal)),Mx,64*U,17,P.Time <= Goal ? Mint : Gold);
			Y = 92*U;
		}
		auto Strip = [&](int32 Id, const FString& S, FLinearColor Col) { Plate(Mid-200*U,Y,400*U,42*U); Img(Id,Mid-194*U,Y+2*U,38*U); Text(S,Mid-148*U,Y+10*U,17,Col); Y += 50*U; };
		if (P.Owed() && !P.Out())
		{
			// The three pictures themselves call for a choice.
			Plate(Mid-200*U,Y,400*U,84*U,true);
			for (int K=0; K<3; ++K) Img(FFacBook::CardPic(P.CardAt(P.Picks,K)),Mid+(-190+74*K)*U,Y+7*U,70*U);
			Text(TEXT("Vyber si kartu"),Mid+40*U,Y+18*U,18,Gold);
			Text(TEXT("stiskni  [K]"),Mid+40*U,Y+44*U,17,White);
			Y += 92*U;
		}
		else if (P.Lay && P.Time < 45)
		{
			// The first thing to know: what is different today.
			Plate(Mid-300*U,Y,600*U,142*U);
			for (int N=0; N<2; ++N)
			{
				const Trait T = Trait(P.TraitAt(N));
				Img(FFacBook::TraitPic(P,T),Mid-290*U,Y+(7+66*N)*U,60*U);
				Text(FFacBook::TraitName[T],Mid-220*U,Y+(14+66*N)*U,19,Gold);
				Text(FFacBook::TraitText(P,T),Mid-220*U,Y+(40+66*N)*U,16,White);
			}
			Y += 150*U;
		}
		if (P.Want.What) Strip(P.Want.What,FString::Printf(TEXT("Zakázka  %d / %d,  zbývá %s"),P.Want.Have,P.Want.N,*Clock(P.Want.Left)),Gold);
		if (G->M.Help.What) Strip(G->M.Help.What,FString::Printf(TEXT("Zával  %d / %d,  pomoz klávesou  [T]"),G->M.Help.Have[0]+G->M.Help.Have[1],G->M.Help.N),Bad);
		int Offers = 0;
		for (const Offer& O : G->M.Offers) Offers += O.From != C->Side;
		if (Offers) Strip(Pic::Coin,FString::Printf(TEXT("Nabídky od kámoše: %d,  otevři  [T]"),Offers),Mint);
		// Signs over machines that stand still, and over places.
		auto Sign = [&](int I, double Z, const FString& S, FLinearColor Col, double Range)
		{
			FVector2D At;
			const FVector World = Hall::Origin(C->Side)+Hall::Center(I)+FVector(0,0,Z);
			if (FVector::Dist2D(World,C->GetActorLocation()) < Range && PC->ProjectWorldLocationToScreen(World,At) && At.X > 0 && At.X < SX && At.Y > 130*U && At.Y < SY-150*U) Text(S,At.X,At.Y,17,Col,.5f);
		};
		const int Aim = C->Aimed(PC->PickBot >= 0 ? 4000 : 420);
		for (int I=0; I<Wide*Factory::High; ++I)
		{
			const Tile& T = P.Tiles[I];
			if (T.K == Seller) Sign(I,190,P.Want.What ? FString::Printf(TEXT("VÝKUP   zakázka: %s %d / %d"),Hall::ItemName[P.Want.What],P.Want.Have,P.Want.N) : FString(TEXT("VÝKUP")),Gold,2600);
			else if (T.K == Relic && P.Known(I)) { if (const Spot* Q = P.SpotAt(I); Q && Q->State == 1) Sign(I,Q->What == Gate ? 270 : 190,Q->What == Cache ? TEXT("BEDNA  [E]") : Q->What == Goblin ? TEXT("SKŘET  [E]") : TEXT("STARÁ BRÁNA  [E]"),Mint,1500); }
			else if (T.K == Shield && I/Wide == MidY) Sign(I,230,P.Out() ? TEXT("VEN!") : G->M.Help.What ? TEXT("ZÁVAL!  [T]") : TEXT("RAZICÍ ŠTÍT"),P.Out() || !G->M.Help.What ? Mint : Bad,4000);
			else if (T.State == Broken) Sign(I,190,TEXT("ROZBITÝ!  [E]"),Bad,2600);
			else if (I != Aim && T.State != Working && (T.K == Extractor || T.K == Furnace || T.K == Assembler || T.K == Generator)) Sign(I,175,WhyText[T.State],T.State == Depleted ? Dim : Gold,900);
		}
		for (TActorIterator<AFacChar> It(GetWorld()); It; ++It)
		{
			FVector2D At;
			if (*It != C && It->Side == C->Side && It->GetPlayerState() && PC->ProjectWorldLocationToScreen(It->GetActorLocation()+FVector(0,0,118),At)) Text(It->GetPlayerState()->GetPlayerName().Left(16),At.X,At.Y,19,White,.5f);
		}

		// What is under the cross.
		const float CY = SY*.5f;
		Panel(Mid-3*U,CY-3*U,6*U,6*U,White);
		if (Aim >= 0 && !PC->BuildKind)
		{
			const Tile& T = P.Tiles[Aim];
			FString Name, More;
			if (T.K)
			{
				Name = Hall::KindName[T.K];
				if ((T.K == Furnace || T.K == Assembler) && T.Set) Name += FString(TEXT(": "))+Hall::ItemName[Recipes[T.Set-1].Out];
				if (T.K == Extractor) { Name += FString(TEXT(": "))+Hall::ItemName[P.Ore[Aim]]; More = FString::Printf(TEXT("%s, v zemi zbývá %d"),WhyText[T.State],P.Left[Aim]); }
				else if (T.K == Furnace || T.K == Assembler) More = T.Set ? FString::Printf(TEXT("%s,   %s"),WhyText[T.State],*RecipeText(Recipes[T.Set-1],P)) : FString(TEXT("[E]  vyber, co má vyrábět"));
				else if (T.K == Generator) More = T.State == Working ? FString::Printf(TEXT("běží, uhlí %d"),T.A) : FString(TEXT("přines uhlí"));
				else if (T.K == Rock)
				{
					static const TCHAR* Kinds[] = { TEXT("Hlína"), TEXT("Skála"), TEXT("Tvrdá skála"), TEXT("Žula") };
					Name = Kinds[P.Hard(Aim)];
					if (P.Ore[Aim]) Name += FString(TEXT(", je v ní "))+Hall::ItemName[P.Ore[Aim]];
					if (P.Hisses(Aim)) More = TEXT("Syčí to! Za ní je plyn, který zastaví stroje v okolí.");
					else if (!P.CanDig(Aim)) More = TEXT("Moc tvrdá. Vylepši Ruce a batoh, nebo použij nálož.");
					else if (P.HitAt == Aim && P.Hits) More = FString::Printf(TEXT("%d / %d"),P.Hits,P.RockHits(Aim));
					else More = P.Bag[Charge]+P.Store[Charge] ? TEXT("Drž levé tlačítko a kopej,  [E]  odstřel náloží") : TEXT("Drž levé tlačítko a kopej");
				}
				else if (T.K == Relic) Name = T.Set == Cache ? TEXT("Zapomenutá bedna") : T.Set == Goblin ? TEXT("Skřet") : TEXT("Stará brána"), More = T.Set == Cache ? TEXT("[E]  otevřít") : T.Set == Goblin ? *FString::Printf(TEXT("[E]  dát %d želez a něco dostat"),P.GoblinPrice()) : TEXT("[E]  přeskočit vrstvu za 24 krystalů, 15 náloží a 20 kol");
				else if (T.K == Seller) More = P.Bagged() ? TEXT("[E]  prodat batoh") : TEXT("[E]  ceny");
				else if (T.K == Shield) More = TEXT("[E]  vložit zboží z batohu, nebo ukázat, co chce");
				else if (T.K == Sorter) More = T.Set ? FString(TEXT("rovně jede "))+Hall::ItemName[T.Set] : FString(TEXT("[E]  vyber, co má jet rovně"));
				else if (T.K == Chest) More = TEXT("[E]  otevřít");
				else if (T.Load) More = FString(TEXT("[E]  sebrat: "))+Hall::ItemName[T.Load];
			}
			else if (P.Ore[Aim]) { Name = Hall::ItemName[P.Ore[Aim]]; More = P.Left[Aim] ? FString::Printf(TEXT("v zemi zbývá %d"),P.Left[Aim]) : FString(TEXT("skoro vyčerpané")); }
			if (!Name.IsEmpty()) { Text(Name,Mid,CY+20*U,20,White,.5f); Text(More,Mid,CY+46*U,17,T.State == Broken ? Bad : Dim,.5f); }
		}

		// Bottom: buildings, and one sentence about what to do next.
		const float Box = 86*U, X0 = Mid-Box*4.5f, Ys = SY-104*U;
		for (int I=0; I<9; ++I)
		{
			const int K = AFacPC::Hotbar[I];
			const bool bOn = PC->BuildKind == K, bCash = P.Cash >= Cost[K];
			const float X = X0+Box*I;
			Plate(X+4*U,Ys,Box-8*U,80*U,bOn);
			Img(Pic::Of(Kind(K)),X+13*U,Ys+2*U,60*U,bCash ? 1 : .35f);
			Text(FString::FromInt(I+1),X+10*U,Ys+3*U,16,bOn ? Gold : Dim);
			Text(FString::FromInt(int(Cost[K])),X+Box-10*U,Ys+58*U,16,bCash ? Gold : Bad,1);
		}		FString Hint;
		int Drill = 0, Oven = 0, Rail = 0;
		int Room = 0;
		for (int I=0; I<Wide*Factory::High; ++I) Room += P.Known(I);
		for (const Tile& T : P.Tiles) { Drill += T.K == Extractor; Oven += T.K == Furnace; Rail += T.K == Belt; }
		if (G->Winner >= 0) Hint = G->Winner == C->Side ? TEXT("VYHRÁVÁŠ! Jsi venku jako první.  [Esc]  nová hra") : TEXT("Soupeř byl venku dřív.  [Esc]  chceš odvetu?");
		else if (!H->bRun) Hint = TEXT("Čekáme na kámoše. Kód najdeš pod klávesou  [Esc]");
		else if (PC->PickBot >= 0) Hint = PC->PickStage ? TEXT("Klikni, KAM to má robot nosit.   Pravé tlačítko = zrušit") : TEXT("Klikni, ODKUD má robot brát.   Pravé tlačítko = zrušit");
		else if (PC->BuildKind) Hint = PC->BuildKind == Belt ? TEXT("Drž levé tlačítko a táhni.   Pravé = zbourat   Q = konec") : PC->BuildKind == Extractor ? TEXT("Polož ho na barevné ložisko.   R = otočit výstup   Q = konec") : TEXT("Levé = postavit   R = otočit   Pravé = zbourat   Q = konec");
		else if (!P.Phase)
		{
			if (!Drill && P.Bagged() >= P.BagMax()) Hint = TEXT("Batoh je plný. Dones ho k VÝKUPU a stiskni  [E]");
			else if (!Drill && P.Cash < Cost[Extractor]) Hint = P.Bagged() ? TEXT("Kopej dál, nebo prodej batoh ve výkupu.") : TEXT("Najdi v podlaze ložisko a drž na něm levé tlačítko. Železo je nejblíž.");
			else if (!Drill) Hint = TEXT("Máš na první vrták! Stiskni  [2]  a polož ho na ložisko železa.");
			else if (Rail < 2) Hint = TEXT("Teď  [1]  a natáhni dopravník od vrtáku k výkupu. Peníze pak chodí samy.");
			else if (Room < 66) Hint = TEXT("Málo místa? Drž levé tlačítko na skále a prokopej se dál. Mapu hory máš pod  [M].");
			else if (!Oven) Hint = TEXT("Postav pec  [3]  do cesty rudě a klávesou  [E]  vyber Železo. Má skoro trojnásobnou cenu.");
			else Hint = TEXT("Teď veď kámen a železo k razicímu štítu. Kámen z vykopané skály už máš ve skladu.");
		}
		else if (Kop::Advise())
		{
			// Every second at most, and the same sentence stays for a while, so it can be read.
			const float Now = GetWorld()->GetTimeSeconds();
			if (Now > AskAt)
			{
				const FString New = AdviceText(P.Advise(),G->bSolo ? nullptr : &G->Hall(1-C->Side)->P,P);
				AskAt = Now+(New == Advised ? 1 : 4);
				Advised = New;
			}
			Hint = Advised;
		}
		if (PC->BuildKind) Hint = FString(Hall::KindName[PC->BuildKind])+TEXT(".   ")+Hint;
		if (!Hint.IsEmpty()) { Plate(Mid-430*U,Ys-52*U,860*U,38*U); Text(Hint,Mid,Ys-44*U,18,White,.5f); }
	}
	DrawToasts(SY-200*U);
}
