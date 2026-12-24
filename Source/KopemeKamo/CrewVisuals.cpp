#include "Kop.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"

namespace
{
	// Workers occupy the floor below the drone tracks. All attachments are
	// cosmetic; only the server owns picks, cargo and payments.
	void DressWorker(int Job, int I, int Lane, FKit& Body, FKit& Tool, FKit& Boot)
	{
		using namespace Kop;
		const FLinearColor Team = Lane ? FLinearColor(1,.17f,.035f) : FLinearColor(.07f,.42f,1);
		const FLinearColor Caps[] = {Yellow,Teal,Cream,Red};
		const FLinearColor Beard = I%3==0 ? WoodDark : I%3==1 ? Rust : Dark;
		const FLinearColor FaceTone = Skin*(.55f+.15f*((I+Job)%4));
		Body.Paint(Dark).Box({0,0,38},{25,32,14},4);
		Body.Paint(Team).Box({0,0,58},{28,36,36},6);
		Body.Paint(Cream,0,.24f).Box({0,0,51},{29,37,5},1);
		Body.Paint(WoodDark).Box({0,0,41},{29,36,7},1);
		Body.Paint(Steel,.7f).Box({15,0,41},{2,9,6},1);
		Body.Paint(FaceTone).Box({2,0,89},{30,32,32},6);
		Body.Paint(Beard).Box({-9,0,93},{12,34,19},4);
		if (I%2==0) Body.Paint(Beard).Box({12,0,79},{14,30,13},4);
		Body.Paint(FaceTone).Box({18,0,86},{6,7,6},2);
		for (int S : {-1,1})
		{
			Body.Paint(Cream,0,.15f).Box(FVector(14,S*10,64),{2,4,22},.5f);
			Body.Paint(Dark).Box(FVector(17,S*8,91),{3,4,5},1);
			if (Job!=FShiftCrew::Miner)
			{
				Body.Paint(Team*.7f).Box(FVector(4,S*21,60),{17,12,24},5);
				Body.Paint(WoodDark).Box(FVector(15,S*19,54),{16,12,12},4);
			}
		}
		Body.Paint(Caps[Job],.2f).Cyl({1,0,100},21,15,12,10,false);
		Body.Cyl({3,0,98},23,22,4,10,false);
		Body.Paint(Dark).Cyl({19,0,104},6,6,5,8,false,FVector(1,0,0));
		Body.Paint(Warm,0,1.8f).Cyl({24,0,104},4,4,1,8,false,FVector(1,0,0));
		Boot.Paint(Dark*2).Box({0,0,-13},{14,13,28},4);
		Boot.Paint(WoodDark).Box({3,0,-29},{21,15,12},3);
		Boot.Paint(Dark).Box({3,0,-34},{22,16,4},1);
		if (Job==FShiftCrew::Miner)
		{
			for (int S : {-1,1})
			{
				Tool.Paint(Team*.7f).Box(FVector(13,S*19,0),{31,12,14},5);
				Tool.Paint(WoodDark).Box(FVector(29,S*12,0),{12,19,12},4);
			}
			Tool.Paint(Wood).Cyl({14,0,0},3,3,51,7,false,FVector(1,0,0));
			Tool.Paint(Steel,.75f).Box({61,0,0},{11,10,19},3);
			for (int S : {-1,1}) Tool.Cyl(FVector(61,0,8*S),6,.5f,18,6,false,FVector(-.25,0,S).GetSafeNormal());
		}
		else if (Job==FShiftCrew::Porter)
		{
			Body.Paint(Wood).Box({-24,0,60},{22,36,32},4);
			for (int Z : {49,71}) Body.Paint(Steel,.5f).Box(FVector(-24,0,Z),{24,37,4},1);
			Tool.Paint(WoodDark).Rock({0,0,0},{11,17,11},I+51);
			Tool.Paint(Warm).Rock({-3,6,6},{7,8,7},I+76);
		}
		else
		{
			Tool.Paint(WoodDark).Box({0,0,0},{4,32,24},1);
			Tool.Paint(Cream).Box({-2,0,0},{2,27,21},0);
			for (int J=0; J<3; ++J)
				Tool.Paint(Job==FShiftCrew::Broker ? Teal : Rust).Box(FVector(-3,0,6-J*5),{1,21-J*3,2},0);
			if (Job==FShiftCrew::Foreman) Body.Paint(Red).Box({0,0,113},{12,10,4},1);
		}
	}
}

void AMountainSide::AnimateCrew(float Dt)
{
	const FShiftCrew& C = Run.Crew;
	constexpr int Count = 24;
	if (!C.Size())
	{
		for (auto* Worker : Workers)
			if (Worker && Worker->IsVisible()) Worker->SetVisibility(false,true);
		return;
	}
	if (Workers.IsEmpty())
	{
		Workers.SetNumZeroed(Count);
		CrewTools.SetNumZeroed(Count);
		LeftBoots.SetNumZeroed(Count);
		RightBoots.SetNumZeroed(Count);
	}
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this,0);
	const FVector Eye = Cam ? Mountain::WorldPoint(Cam->GetCameraLocation(),Lane) : FVector::ZeroVector;
	const FVector Aim = Run.HasVein() ? Run.VeinCenter()-Eye : FVector::ZeroVector;
	const double Length = Aim.SizeSquared();
	const double Wall = Mountain::Face(Run.Dug);
	const float Now = GetWorld()->GetTimeSeconds();
	const bool Dig = C.Owned[FShiftCrew::Miner] && !C.bRest && !Run.Outside() && Run.Dirt.Num()<Mountain::MaxLoose-4 && Run.Bag(-1)<Mountain::GroundLimit-4;
	int Slot = 0;
	int Budget = 3;
	for (int Job=0; Job<4; ++Job)
	for (int I=0; I<C.Limit(Job); ++I,++Slot)
	{
		auto*& Body = Workers[Slot];
		auto*& Tool = CrewTools[Slot];
		if (I>=C.Owned[Job] || (Job==FShiftCrew::Porter && !C.Porters.IsValidIndex(I)))
		{
			if (Body && Body->IsVisible()) Body->SetVisibility(false,true);
			continue;
		}
		const int S = I%2 ? -1 : 1;
		const float Phase = Now*2.f+I*2.7f;
		FVector P;
		float Heading = 0, Stride = 0, Swing = 0;
		bool Carrying = false;
		if (Job==FShiftCrew::Miner)
		{
			P = FVector(Wall-65.,C.WorkY(I,Run.Drill>0),1.);
			Swing = Dig ? 22.f+43.f*FMath::Sin(Phase*(1.3f+.18f*C.Training[0])) : -32.f;
		}
		else if (Job==FShiftCrew::Porter)
		{
			const FFleetRoute& Route = C.Porters[I];
			Carrying = Route.Load>0;
			Heading = Route.bReturning ? 180.f : 0.f;
			// Spread out workers waiting at either end without changing their routes.
			const double End = Wall-130.-(I/2)*41.;
			const double Track = 55.+(I/2%2)*47.;
			P = FVector(FMath::Clamp(Route.Pos.X,-177.+(I/2)*41.,End),S*Track,1.);
			// Pairs share two footpaths on each side. Stagger matching trips.
			if (I>=4)
			{
				const FFleetRoute& Ahead = C.Porters[I-4];
				const double Gap = Ahead.Pos.X-Route.Pos.X;
				if (Ahead.bReturning==Route.bReturning && FMath::Abs(Gap)<41.)
					P.X = FMath::Clamp(P.X-(41.-FMath::Abs(Gap)),-177.+(I/2)*41.,End);
			}
			if (Body && Body->IsVisible())
			{
				const FVector Prev = Body->GetRelativeLocation();
				const double Delta = P.X-Prev.X;
				if (FMath::Abs(Delta)<220.)
				{
					P.X = Prev.X+Delta*FMath::Min(1.f,Dt*13.f);
					if (FMath::Abs(Delta)>1.5)
					{
						Heading = Delta<0 ? 180.f : 0.f;
						Stride = 32.f*FMath::Sin(float(P.X*.067)+I);
						P.Z += FMath::Abs(Stride)*.075f;
					}
				}
			}
		}
		else
		{
			P = FVector(Job==FShiftCrew::Foreman ? Wall-320.-I/2*61. : -150.+I/2*61.,S*191.,1.);
			Heading = -S*76.f;
			Swing = -22.f+5.f*FMath::Sin(Phase);
		}
		if (!Body)
		{
			if (Budget<=0) continue;
			--Budget;
			FKit Suit, Gear, Boot;
			DressWorker(Job,I,Lane,Suit,Gear,Boot);
			Body = Kop::Make(this,Cave,Suit,P);
			const FVector Pivot = Job==FShiftCrew::Miner ? FVector(0,0,67) :
				Job==FShiftCrew::Porter ? FVector(-24,0,76) : FVector(24,0,60);
			Tool = Kop::Make(this,Body,Gear,Pivot);
			LeftBoots[Slot] = Kop::Make(this,Body,Boot,FVector(0,-8,36));
			RightBoots[Slot] = Kop::Make(this,Body,Boot,FVector(0,8,36));
			for (auto* Part : {Body,Tool,LeftBoots[Slot],RightBoots[Slot]}) Part->SetCastShadow(false);
			Body->SetRelativeScale3D(FVector(.84));
		}
		const FVector Offset = (P+FVector(0,0,54))-Eye;
		const double Along = Length>1. ? FMath::Clamp(FVector::DotProduct(Offset,Aim)/Length,0.,1.) : 0.;
		const bool Visible = !Cam || (Offset.SizeSquared()>83.*83. && (Offset-Aim*Along).SizeSquared()>50.*50.);
		if (Body->IsVisible()!=Visible) Body->SetVisibility(Visible,true);
		if (!Visible) continue;
		Body->SetRelativeLocationAndRotation(P,FRotator(0,Heading,0));
		const bool bShow = Job!=FShiftCrew::Porter || Carrying;
		if (Tool->IsVisible()!=bShow) Tool->SetVisibility(bShow);
		if (Job!=FShiftCrew::Porter) Tool->SetRelativeRotation(FRotator(Swing,0,0));
		if (Job==FShiftCrew::Porter)
		{
			LeftBoots[Slot]->SetRelativeRotation(FRotator(Stride,0,0));
			RightBoots[Slot]->SetRelativeRotation(FRotator(-Stride,0,0));
		}
	}
}
