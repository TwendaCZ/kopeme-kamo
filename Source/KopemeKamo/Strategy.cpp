// Three galleries, raw materials, the furnace and steel braces.
#include "Kop.h"
#include "Components/BoxComponent.h"
#include "ProceduralMeshComponent.h"

FTransform FMountainRun::LaneX(int Lane)
{
	// Local X points into the gallery, local Y across it.
	return Lane ? FTransform(FRotator(0, Lane == 1 ? -90 : 90, 0), FVector(60,0,0)) : FTransform::Identity;
}

int FMountainRun::LaneOf(FVector P)
{
	if (P.Y < -315) return 1;
	if (P.Y > 315) return 2;
	return P.X > 345 ? 0 : -1;
}

FVector FMountainRun::Path(FVector From, FVector To)
{
	const int Here = LaneOf(From);
	// Leave a gallery through its mouth and enter a side one from the crossing, never through rock.
	const bool bInside = FMath::Abs(From.Y) > 225, bWantsIn = FMath::Abs(To.Y) > 225;
	return (Here != -1 && LaneOf(To) != Here) || (bWantsIn && From.X < -200) || (bInside && !bWantsIn && From.X > -200 && To.X < -130) ? FVector(60,0,0) : To;
}

int64 FMountainRun::Gate(int Lane, int Index)
{
	static const int64 SideGates[] = { 60, 100000, 1000000000LL };
	if (Lane) return Index < 3 ? SideGates[Index] : -1;
	return Index < int(UE_ARRAY_COUNT(Mountain::Seams)) ? Mountain::Seams[Index].Threshold : -1;
}

double FMountainRun::FaceAt(int Lane) const
{
	return FaceFor(Lane,Depth(Lane));
}

bool FMountainRun::AtGate(int Lane) const
{
	const int64 G = Gate(Lane,Braces[Lane]);
	return G >= 0 && Depth(Lane) >= G;
}

bool FMountainRun::CanMake(int Recipe) const
{
	if (Recipe && Stock[Recipe+2] >= 999) return false;
	return Recipe == 1 ? Stock[0] >= 2 && Stock[1] >= 1 : Recipe == 2 ? Stock[3] >= 2 && Stock[2] >= 1 : false;
}

int64 FMountainRun::Take(int Item, int Count)
{
	Count = FMath::Min(Count,Stock[Item]);
	if (Count <= 0) return 0;
	const int64 Value = Count == Stock[Item] ? StockValue[Item] : StockValue[Item] / Stock[Item] * Count;
	Stock[Item] -= Count;
	StockValue[Item] -= Value;
	return Value;
}

int AMountainSide::Unload(int32 OwnerId)
{
	int Count = 0;
	for (int i=Run.Dirt.Num()-1; i>=0; --i)
	{
		const FMountainClod D = Run.Dirt[i];
		if (D.Carrier != OwnerId || !D.Kind || Run.Stock[D.Kind-1] >= 999) continue;
		Run.Put(D.Kind-1,1,D.Value);
		Run.Dirt.RemoveAt(i);
		++Count;
	}
	if (Count)
	{
		Award(Count * (OwnerId == Mountain::HaulerId ? 1 : 2));
		MultiSfx(TEXT("S_Ore"),Kop::Stations[1],.45f,.9f);
	}
	return Count;
}

void AMountainSide::StoreRaw(int Item, int Count, int64 Value)
{
	if (Count <= 0) return;
	const int Fits = FMath::Clamp(999-Run.Stock[Item],0,Count);
	const int64 Kept = Fits == Count ? Value : Value/Count*Fits;
	if (Fits) Run.Put(Item,Fits,Kept);
	Run.Cash += Value-Kept;
}

void AMountainSide::WorkFurnace(float Dt)
{
	if (!Run.Job)
	{
		if (!Run.CanMake(Run.Mode)) return;
		// Processing triples the value of what goes in, at every stage of the game.
		const int64 Value = Run.Mode == 1 ? Run.Take(0,2) + Run.Take(1,1) : Run.Take(3,2) + Run.Take(2,1);
		Run.JobValue = Value * 3;
		Run.Job = Run.Mode;
		JobTime = 0;
		Changed();
		return;
	}
	JobTime += Dt;
	if (JobTime < Run.JobLength()) return;
	Run.Put(Run.Job == 1 ? 3 : 4,1,Run.JobValue);
	Award(Run.Job == 1 ? 4 : 10);
	MultiSfx(TEXT("S_Clink"),Kop::Stations[1],.6f,Run.Job == 1 ? .8f : 1.2f);
	Run.Job = 0;
	Run.JobValue = 0;
	JobTime = 0;
	RecordCraft();
	Changed();
}

// An empty plot shows where a building can go. Every level visibly adds to it.
void AMountainSide::BuildSite(int B)
{
	using namespace Kop;
	const int L = Run.Builds[B];
	SiteLevel[B] = L;
	if (SiteBlocks.IsValidIndex(B)) SiteBlocks[B]->SetCollisionEnabled(L ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (Sites[B]) Sites[B]->DestroyComponent();
	const FLinearColor Mint(.22f,1.f,.82f), Ice(.34f,.76f,1.f);
	FKit K;
	for (int S : {-1,1})
		K.Paint(Yellow,0,L ? 0 : .5f).Box(FVector(0,S*62,1),{160,5,3},0).Box(FVector(S*78,0,1),{5,124,3},0);
	if (L) K.Paint(Steel*.4f,.4f).Box({0,0,6},{146,112,12},3);
	switch (L ? B : -1)
	{
	case 0: // generator
		for (int i=0; i<L; ++i)
		{
			const FVector P(i*44-22*(L-1),0,0);
			K.Paint(Teal,.4f).Box(P+FVector(0,0,55),{38,84,86},6);
			K.Paint(Mint,0,1.6f).Box(P+FVector(0,-44,70),{22,4,9},1).Box(P+FVector(0,44,70),{22,4,9},1);
			K.Paint(Steel,.8f).Cyl(P+FVector(0,20,98),8,8,70);
			K.Paint(Yellow,.4f).Cyl(P+FVector(0,-16,98),15,15,16);
		}
		break;
	case 1: // belts
		K.Paint(Teal,.35f).Box({0,0,32},{126,66,42},6);
		K.Paint(Dark*1.7f).Box({0,0,60},{132,46,6},0);
		for (int S : {-1,1})
		{
			K.Paint(Steel,.8f).Cyl(FVector(S*66,-23,56),10,10,46,14,true,FVector(0,1,0));
			K.Paint(Yellow,.2f).Box(FVector(0,S*28,60),{150,8,16},3);
			K.Paint(Steel*.6f,.7f).Cyl(FVector(-34,S*33,32),15,15,4,8,false,FVector(0,S,0)).Cyl(FVector(-9,S*33,26),10,10,4,8,false,FVector(0,S,0));
			for (int i=0; i<3; ++i) K.Paint(i < L ? Mint : Dark*2,0,i < L ? 1.4f : 0).Box(FVector(18+i*15,S*34,34),{9,4,9},1);
		}
		for (int i=0; i<4; ++i) K.Paint(Yellow*.8f,0,.22f).Box(FVector(i*34-51,0,63.4f),{7,36,1.4f},0);
		for (int i=0; i<L; ++i) K.Paint(i == 0 ? Wood*1.4f : i == 1 ? Rust*2 : Dark*2).Rock(FVector(i*40-40,0,75),{16,15,13},51+i);
		break;
	case 2: // ventilation
		K.Paint(Steel*.7f,.6f).Box({0,0,70},{110,90,116},6);
		for (int i=0; i<L; ++i)
			for (int S : {-1,1})
			{
				const FVector P(0,S*46,34+i*38);
				K.Paint(Dark).Cyl(P,17,17,3,14,true,FVector(0,S,0));
				for (int J=0; J<4; ++J) K.Paint(Ice,.3f,.5f).Box(P+FVector(9*FMath::Cos(J*PI/2),S*4,9*FMath::Sin(J*PI/2)),J%2 ? FVector(6,2,15) : FVector(15,2,6),0);
			}
		K.Paint(Steel,.7f).Cyl({0,0,128},24,24,180);
		break;
	case 3: // sorter
		K.Paint(Red*.8f,.3f).Box({0,0,62},{120,76,50},5);
		K.Paint(Steel,.7f).Cyl({0,0,88},26,58,48,4,false);
		for (int i=0; i<L; ++i) K.Paint(Dark).Box(FVector(i*44-44,0,24),{38,96,22},3).Paint(i == 0 ? Wood : i == 1 ? Rust*2.2f : Ice,0,i == 2 ? .7f : 0).Rock(FVector(i*44-44,40,36),{15,12,9},9+i).Rock(FVector(i*44-44,-40,36),{15,12,9},19+i);
		break;
	case 4: // charger
		for (int i=0; i<L; ++i)
		{
			const FVector P(i*46-23*(L-1),0,0);
			K.Paint(Dark*2,.4f).Box(P+FVector(0,0,62),{34,60,100},6).Paint(Yellow).Box(P+FVector(0,0,115),{38,64,8},2);
			for (int S : {-1,1}) K.Paint(Mint,0,1.5f).Box(P+FVector(0,S*31,80),{16,3,26},1).Paint(Red).Cyl(P+FVector(0,S*33,30),4,4,34);
		}
		break;
	case 5: // survey
		for (int i=0; i<3; ++i) K.Paint(Wood).Cyl(FVector(46*FMath::Cos(i*2.1),46*FMath::Sin(i*2.1),8),5,5,118,6,false,FVector(-.36*FMath::Cos(i*2.1),-.36*FMath::Sin(i*2.1),1).GetSafeNormal());
		K.Paint(Steel,.7f).Cyl({0,0,112},16,16,14).Paint(Yellow,.6f).Cyl({-26,0,136},13,17,54,12,true,FVector(1,0,.2f).GetSafeNormal());
		for (int i=0; i<L; ++i) K.Paint(Ice,.1f,1).Cyl(FVector(i*34-34,0,12),9,1,36,6,false);
		break;
	default: // empty plot
		K.Paint(Wood).Box({0,0,24},{6,6,48},1).Paint(Yellow).Box({0,0,56},{44,5,24},2);
		break;
	}
	Sites[B] = Make(this,Cave,K,Site(B));
}