#pragma once
#include "Fac.h"
#include "Pic.h"
#include "UiKit.h"

using SW = TSharedRef<SWidget>;

// Builds the page of an open window. Everything shown is also counted into Stamp, so the window is redrawn only when something changed.
class FFacBook
{
public:
	FFacBook(AFacPC& InPC, const AFacState& InG, const AKopHall& InH) : PC(InPC), G(InG), H(InH), P(InH.P), Who(InH.Team), Pal(InG.bSolo || !InG.Hall(1-InH.Team) ? nullptr : &InG.Hall(1-InH.Team)->P) {}
	SW Page();
	uint32 Stamp = 1;
	static const TCHAR* const WhyText[Factory::NumWhys];
	static const TCHAR* const JobName[Factory::NumJobs];
	static const TCHAR* const TraitName[Factory::NumTraits];
	static FString TraitText(const Factory::Plant& P, Factory::Trait T);
	static int32 TraitPic(const Factory::Plant& P, Factory::Trait T);
	static const TCHAR* const CardName[Factory::NumCards];
	static FString CardText(const Factory::Plant& P, Factory::Perk C);
	static int32 CardPic(Factory::Perk C);

private:
	AFacPC& PC;
	const AFacState& G;
	const AKopHall& H;
	const Factory::Plant& P;
	int Who;
	const Factory::Plant* Pal;

	void Mark(uint32 V) { Stamp = HashCombine(Stamp,V); }
	TFunction<void()> Do(uint8 What, int I, int A = 0, int B = 0, int C = 0) { return [Pc = &PC,What,I,A,B,C] { Pc->Do(What,I,A,B,C); }; }
	static const FButtonStyle* Look(bool bOn);
	SW Text(const FString& S, int Size, FLinearColor C = Ui::CWhite, const ANSICHAR* Kind = "Bold", bool bWrap = false, ETextJustify::Type Just = ETextJustify::Left);
	SW Img(int32 Id, float Size, float Alpha = 1);
	SW Plate(SW In, FMargin Pad, const FSlateBrush* Look = nullptr);
	SW Press(SW In, bool bOk, TFunction<void()> Fn, const FButtonStyle* Look, FMargin Pad);
	SW Push(const FString& S, bool bOk, TFunction<void()> Fn, bool bMain = false, int Size = 15);
	SW Bar(float Part, FLinearColor C, float High);
	SW Chip(int32 Id, const FString& S, float Size, FLinearColor C = Ui::CWhite);
	SW Side(Factory::Item What, int N, int64 Cash, float Size = 48);
	SW Drawer(int32 I, int N, bool bOn, TFunction<void()> Fn, float Wide, bool bLabel = true);
	SW Limits(Factory::Item I);
	SW Mountain();
	SW Overview();
	SW Map();                                    // the mountain from above
	SW Store();
	SW MachinePage();
	SW Robots();
	SW Research();
	SW Cards();                                  // one of three after every layer
	SW Traits(float Size);                       // what is special about this mountain
	SW Taken(const Factory::Plant& Of, float Size);
	SW Trade();
};
