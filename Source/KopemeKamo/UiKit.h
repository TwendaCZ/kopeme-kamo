// Colours, plates and buttons shared by all windows. The look: an enamelled parts cabinet in a workshop,
// dark drawers with the goods inside and paper labels under them. Yellow is only for what you can do now.
#pragma once
#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "IPAddress.h"
#include "SocketSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace Ui
{
	inline FLinearColor Hex(uint32 C, float A = 1) { FLinearColor L = FLinearColor::FromSRGBColor(FColor(uint8(C >> 16), uint8(C >> 8), uint8(C))); L.A = A; return L; }
	inline const FLinearColor CBg = Hex(0x1F3B3B, .985f), CWell = Hex(0x122322), CRaised = Hex(0x33595A), CPaper = Hex(0xE8DDC0), CInk = Hex(0x17211F),
		CGold = Hex(0xF6B626), CWhite = Hex(0xF3ECDA), CDim = Hex(0x9DB3AC), CRed = Hex(0xF0694A), CGood = Hex(0xA9DB8B);

	inline FButtonStyle MakeBtn(FLinearColor C, FLinearColor Edge, float Wide, float R = 4.f)
	{
		auto B = [&](float K) { FLinearColor X = C * K; X.A = C.A; return FSlateRoundedBoxBrush(X, R, Edge, Wide); };
		return FButtonStyle().SetNormal(B(1)).SetHovered(FSlateRoundedBoxBrush(FLinearColor(C.R * 1.35f, C.G * 1.35f, C.B * 1.35f, FMath::Max(C.A, .2f)), R, CPaper, FMath::Max(Wide, 2.f))).SetPressed(B(.75f))
			.SetDisabled(FSlateRoundedBoxBrush(Hex(0x1A2F2E), R)).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0, 2, 0, 0));
	}
	inline const FButtonStyle& Btn(bool bMain)
	{
		static const FButtonStyle A = MakeBtn(CGold, CGold, 0), B = MakeBtn(CRaised, CRaised, 0);
		return bMain ? A : B;
	}
	inline const FSlateBrush* Card() { static const FSlateRoundedBoxBrush B(CBg, 8.f, Hex(0x0B1615), 3.f); return &B; }
	inline const FSlateBrush* Row() { static const FSlateRoundedBoxBrush B(Hex(0x2A4B4B), 4.f); return &B; }
	inline const FSlateBrush* Well() { static const FSlateRoundedBoxBrush B(CWell, 4.f); return &B; }
	inline const FSlateBrush* Paper() { static const FSlateRoundedBoxBrush B(CPaper, 2.f); return &B; }

	inline FSlateFontInfo Face(int32 Size, const ANSICHAR* Kind = "Bold") { return FCoreStyle::GetDefaultFontStyle(Kind, Size); }
	inline TSharedRef<STextBlock> Txt(const FString& S, int32 Size, FLinearColor C, bool bBold = true)
	{
		return SNew(STextBlock).Text(FText::FromString(S)).Font(Face(Size, bBold ? "Bold" : "Regular")).ColorAndOpacity(C).AutoWrapText(true);
	}
	inline TSharedRef<SWidget> Button(const FString& S, TFunction<void()> Fn, bool bMain = false, int32 Size = 16)
	{
		return SNew(SButton).ButtonStyle(&Btn(bMain)).HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(18, 11))
			.OnClicked_Lambda([Fn] { Fn(); return FReply::Handled(); })[SNew(STextBlock).Text(FText::FromString(S)).Font(Face(Size)).ColorAndOpacity(bMain ? CInk : CWhite)];
	}
	inline FString MyIPs()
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
	inline FSlateFontInfo EditFont() { return FCoreStyle::GetDefaultFontStyle("Regular", 16); }
}
