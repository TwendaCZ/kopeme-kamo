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
	Panel(22*U,22*U,425*U,103*U,Ink);
	Text(FString::Printf(TEXT("HORA %d    /    CESTA VEN"),R.Escapes+1),42*U,35*U,18,Gold);
	Text(FString::Printf(TEXT("%lld.%09lld %%"),R.Dug/1000000000LL,R.Dug%1000000000LL),42*U,58*U,33,White);
	Panel(42*U,107*U,385*U,4*U,Dim*.35f);
	if (R.Dug) Panel(42*U,107*U,385*U*float(double(R.Dug)/Mountain::Goal),4*U,Gold);
	Panel(W-447*U,22*U,425*U,103*U,Ink);
	Text(FString::Printf(TEXT("%lld Kč"),R.Cash),W-42*U,32*U,31,Mint,1);
	Text(FString::Printf(TEXT("Batoh  %d / %d     •     %lld Kč"),Bag,R.Capacity(),Load),W-42*U,78*U,21,White,1);
	Text(FString::Printf(TEXT("%s  +%d     /     %lld za záběr"),Tool,L,R.Power()),42*U,136*U,21,White);
	if (R.Escapes) Text(FString::Printf(TEXT("Trvalá síla   +%lld %%"),25LL*R.Escapes),42*U,166*U,18,Mint);
	const int64 NextPrice = Mountain::Price(0,L);
	if (!C->AtCounter() && NextPrice && !R.Outside())
	{
		const float Fill = FMath::Min(1.f, float(R.Cash+Load)/float(NextPrice));
		Text(FString::Printf(TEXT("Další síla   /   %lld Kč"),NextPrice),W-42*U,136*U,20,Fill>=1 ? Mint : Dim,1);
		Panel(W-427*U,170*U,385*U,5*U,Ink);
		if (Fill>0) Panel(W-427*U,170*U,385*U*Fill,5*U,Mint);
	}
	Panel(Mid-3*U,H/2-3*U,6*U,6*U,C->CanDig(R) ? Gold : White);

	const bool Shop = C->AtCounter();
	const int Nearby = R.Nearest(P);
	const FMountainClod* Closest = nullptr;
	for (const FMountainClod& D : R.Dirt)
		if (D.Carrier < 0 && (!Closest || FVector::Dist2D(D.Pos,P)<FVector::Dist2D(Closest->Pos,P))) Closest = &D;
	auto Marker = [&](FVector Target, const TCHAR* Name, FLinearColor Col)
	{
		FVector2D Screen;
		if (PC->ProjectWorldLocationToScreen(Target,Screen) && Screen.Y > 165*U && Screen.Y < H-155*U)
			Text(Name,Screen.X,Screen.Y,18,Col,.5f);
	};
	if (!Shop) Marker(FVector(Mountain::Counter,0,180),TEXT("VÝKUP  /  DÍLNA"),Mint);
	if (Closest) Marker(Closest->Pos+FVector(0,0,45),TEXT("HLÍNA"),Gold);
	FString Hint;
	if (Shop)
	{
		const TCHAR* Names[] = { TEXT("Síla nástroje"),TEXT("Batoh +3"),TEXT("Rychlejší kopání"),TEXT("Rychlejší chůze") };
		Panel(Mid-378*U,H*.5f-188*U,756*U,376*U,Ink);
		Text(TEXT("DÍLNA    /    VYLEPŠENÍ PRO CELOU PARTU"),Mid-345*U,H*.5f-162*U,21,Mint);
		for (int i=0; i<4; ++i)
		{
			const int Level = R.Levels[i];
			const int64 Price = Mountain::Price(i,Level);
			const float Y = H*.5f+(-101+i*64)*U;
			if (i == 0 && Price)
				Text(FString::Printf(TEXT("%lld → %lld za záběr"),R.Power(),Mountain::Power(Level+1,R.Escapes)),Mid-345*U,Y+30*U,17,Dim);
			Text(FString::Printf(TEXT("[%d]   %s   •   %d"),i+1,Names[i],Level),Mid-345*U,Y,24,White);
			Text(Price ? FString::Printf(TEXT("%lld Kč"),Price) : FString(TEXT("MAX")),Mid+345*U,Y,24,Price && R.Cash>=Price ? Gold : Dim,1);
		}
		Hint = Bag ? FString::Printf(TEXT("[E]   Prodat celý batoh za %lld Kč"),Load) : TEXT("Číslem nakoupíš. Od výkupu jdi po kolejích ke stěně.");
	}
	else if (Bag && (Bag >= R.Capacity() || (Nearby < 0 && (R.Outside() || !C->CanDig(R)))))
		Hint = FString::Printf(TEXT("Po modrých šipkách k výkupu   •   %.1f m"),FVector::Dist2D(P,FVector(Mountain::Counter,0,0))/100);
	else if (Nearby >= 0)
		Hint = FString::Printf(TEXT("[E]   Sebrat hlínu   +%lld Kč     /     %d na zemi"),R.Dirt[Nearby].Value,R.Bag(-1));
	else if (Closest && (R.Outside() || R.Dirt.Num() >= Mountain::MaxLoose))
		Hint = FString::Printf(TEXT("Hlína %.1f m %s"),FVector::Dist2D(P,Closest->Pos)/100,Closest->Pos.X<P.X ? TEXT("směrem k výkupu") : TEXT("směrem ven"));
	else if (R.Outside())
		Hint = P.X < Mountain::Exit ? TEXT("Průchod je otevřený. Vyjdi na světlo!") :
			R.Dirt.Num() ? TEXT("Prodejte zbývající hlínu.") : !PC->HasAuthority() ? TEXT("Další horu zahájí hostitel.") :
			TEXT("[N]   Nová hora   •   od lžičky a 0 Kč   •   trvale +25 % síly");
	else if (Bag && C->CanDig(R))
		Hint = FString::Printf(TEXT("Kopej dál   •   volná místa v batohu %d   /   výkup za tebou"),R.Capacity()-Bag);
	else Hint = C->CanDig(R) ? TEXT("Drž levé tlačítko myši a kopej před sebe") : TEXT("Přistup k hnědé stěně a zamiř před sebe");
	Panel(Mid-465*U,H-106*U,930*U,67*U,Ink);
	Text(Hint,Mid,H-90*U,24,White,.5f);
	for (FToast& T : Toasts) T.T += GetWorld()->GetDeltaSeconds();
	Toasts.RemoveAll([](const FToast& T){ return T.T>3; });
	if (Toasts.Num()) Text(Toasts.Last().Msg,Mid,H-154*U,24,Toasts.Last().Tone==2 ? Gold : Mint,.5f);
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
	V->AddSlot().AutoHeight().Padding(0,4,0,16)[Txt(TEXT("WASD   pohyb     /     mezerník   skok\nLevé tlačítko   kopat před sebe     /     E   sebrat jednu hroudu\nModré šipky vedou k výkupu. Tam E prodá celý batoh.\n1–4   nakoupit u výkupu     /     N   další hora u východu"), 15, CWhite, false)];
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
	if (IsLocalController() && HasAuthority()) if (AKopGameMode* GM = AKopGameMode::Get(this)) GM->Save();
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
	On(EKeys::LeftMouseButton, [](AKopChar* C) { C->bFire = true; });
	On(EKeys::LeftMouseButton, [](AKopChar* C) { C->bFire = false; }, IE_Released);
	On(EKeys::SpaceBar, [](AKopChar* C) { C->Jump(); });
	On(EKeys::SpaceBar, [](AKopChar* C) { C->StopJumping(); }, IE_Released);
	On(EKeys::E, [](AKopChar* C){ C->ServerUse(0); });
	On(EKeys::One, [](AKopChar* C){ C->ServerUse(1); });
	On(EKeys::Two, [](AKopChar* C){ C->ServerUse(2); });
	On(EKeys::Three, [](AKopChar* C){ C->ServerUse(3); });
	On(EKeys::Four, [](AKopChar* C){ C->ServerUse(4); });
	On(EKeys::N, [](AKopChar* C){ C->ServerUse(5); });
	FInputKeyBinding Esc(FInputChord(EKeys::Escape, false, false, false, false), IE_Pressed);
	Esc.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this, [this] { if (MenuKind == 3) return; if (Menu.IsValid()) CloseMenu(); else OpenMenu(2); });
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
void AKopPC::ClientToast_Implementation(const FString& Msg, uint8 Tone)
{
	if (AKopHUD* H = Cast<AKopHUD>(GetHUD())) H->Toast(Msg, Tone);
	if (Tone == 2) Kop::Sfx2D(this, TEXT("S_Nope"), .4f);
}
