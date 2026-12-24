// Conveyors: every belt level serves one more gallery. The server moves the goods, every player sees them ride.
#include "Kop.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr double BeltY = 195, Pitch = 60, Top = 39; // centre line, one belt segment, where a load rests
	constexpr float BeltSpeed = 170;
	// The hopper stands just behind the first posts, so the crossing stays free.
	double BeltStart(int Lane) { return Lane ? 402 : 460; }
}

int AMountainSide::BeltLength(int Lane) const
{
	return Run.Builds[1] > Lane ? 1 + FMath::Max(0,int((Run.FaceAt(Lane)-110-BeltStart(Lane))/Pitch)) : 0;
}

void AMountainSide::WorkBelts(float Dt)
{
	if (!Run.Builds[1] || (BeltTimer += Dt) < .8f) return;
	BeltTimer = 0;
	bool bMoved = false;
	for (int Lane=0; Lane<FMath::Min(3,Run.Builds[1]); ++Lane)
	{
		for (int i=0; i<Run.Dirt.Num(); ++i)
		{
			const FMountainClod D = Run.Dirt[i];
			if (D.Carrier != -1 || FMath::Max(0,FMountainRun::LaneOf(D.Pos)) != Lane) continue;
			Run.Dirt.RemoveAt(i);
			MultiBelt(Lane,D.bGold ? 4 : D.Kind,D.Pos);
			if (D.Kind) { StoreRaw(D.Kind-1,1,D.Value); Award(1); }
			else Settle(1,D.bGold ? 1 : 0,D.Value,true);
			bMoved = true;
			break;
		}
	}
	if (bMoved) Changed();
}

void AMountainSide::BuildBelt(int Lane, int Parts)
{
	using namespace Kop;
	BeltParts[Lane] = Parts;
	if (Belts[Lane]) Belts[Lane]->DestroyComponent();
	if (Treads[Lane]) Treads[Lane]->DestroyComponent();
	Belts[Lane] = Treads[Lane] = nullptr;
	if (!Parts || GetNetMode() == NM_DedicatedServer) return;

	const FLinearColor Mint(.22f,1.f,.82f);
	const FTransform X = FMountainRun::LaneX(Lane);
	const double A = BeltStart(Lane), B = A + Pitch*(Parts-1), Y = BeltY;
	FKit K;
	// Hopper with a pipe that takes everything to the base under the floor.
	K.Paint(Teal,.35f).Box({A-30,Y,11},{60,62,22},4);
	K.Paint(Dark*.5f).Box({A-29,Y,22},{46,46,3},0);
	K.Paint(Yellow,.2f).Box({A-58,Y,25},{8,64,9},2);
	K.Paint(Steel,.7f).Cyl({A-58,Y,12},9,9,42,10,true,{-1,0,0}).Ball({A-100,Y,12},{11,11,11},10).Cyl({A-100,Y,-2},15,15,6);
	for (int S : {-1,1})
	{
		K.Paint(Yellow,.2f).Box({A-30,Y+S*28,25},{60,8,9},2);
		K.Paint(Steel*.8f,.6f).Box({A+2,Y+S*31,36},{9,7,72},1);
	}
	// The arch hides the end of the belt.
	K.Paint(Yellow,.2f).Box({A+2,Y,75},{14,74,13},2);
	for (int i : {-1,0,1}) K.Paint(Dark).Box(FVector(A+2,Y+i*24,75),{14.6,11,13.4},0);
	K.Paint(Mint,0,1.8f).Ball({A+2,Y,85},{6,6,5},10);

	FKit T;
	if (Parts > 1)
	{
		const double Mid = (A+B)*.5, Len = B-A;
		K.Paint(Dark*1.7f).Box({Mid,Y,23},{Len,46,5},0);
		K.Paint(Dark).Box({Mid,Y,8},{Len,40,3},0);
		for (int S : {-1,1})
		{
			K.Paint(Teal,.35f).Box({Mid,Y+S*26,21},{Len,6,13},0);
			K.Paint(Yellow*.85f,.1f).Box({Mid,Y+S*26,28.5},{Len,6.6,2.4},0);
			K.Paint(Yellow,.2f).Box({B+3,Y+S*28,17},{30,8,28},3);
			K.Paint(Red,0,1.4f).Box({B+3,Y+S*28,33},{8,6,5},1);
		}
		K.Paint(Steel,.8f).Cyl({B+2,Y-23,16},9,9,46,14,true,{0,1,0});
		for (int i=0; i<Parts-1; ++i)
		{
			const double At = A + Pitch*(i+.5);
			K.Paint(Steel*.8f,.7f).Cyl({At,Y-22,15},5,5,44,8,true,{0,1,0});
			if (i%2 == 0)
				for (int S : {-1,1}) K.Paint(Steel*.55f,.6f).Box({At,Y+S*26,7},{9,8,15},0).Box({At,Y+S*27,1},{18,14,3},0);
			// Arrows on the rubber point to the base and make the movement obvious.
			for (int S : {-1,1})
				T.At(FVector(A+Pitch*(i+1),Y+S*10,26.2),FRotator(0,-35*S,0)).Paint(Yellow*.8f,0,.22f).Box(FVector::ZeroVector,{7,25,1.4},0);
		}
		Treads[Lane] = Make(this,Cave,T);
		Treads[Lane]->SetRelativeRotation(X.Rotator());
		Treads[Lane]->SetRelativeLocation(X.TransformPosition(FVector(-BeltShift,0,0)));
	}
	Belts[Lane] = Make(this,Cave,K);
	Belts[Lane]->SetRelativeRotation(X.Rotator());
	Belts[Lane]->SetRelativeLocation(X.GetLocation());
}

void AMountainSide::MultiBelt_Implementation(uint8 Lane, uint8 Kind, FVector_NetQuantize From)
{
	if (GetNetMode() == NM_DedicatedServer || Lane > 2 || Kind > 4) return;
	int Ix = Riding.IndexOfByPredicate([&](const FBeltLoad& L) { return L.Age < 0 && L.Kind == Kind; });
	if (Ix < 0)
	{
		if (Riding.Num() >= 80) return;
		FKit K;
		Kop::ClodModel(K,Kind,Riding.Num());
		Ix = Riding.AddDefaulted();
		Loads.Add(Kop::Make(this,Cave,K));
	}
	FBeltLoad& L = Riding[Ix];
	const double A = BeltStart(Lane) + 8;
	L.Lane = Lane;
	L.Kind = Kind;
	L.From = FMountainRun::LaneX(Lane).InverseTransformPosition(FVector(From));
	L.Entry = FMath::Clamp(L.From.X,A,FMath::Max(A,A + Pitch*(BeltLength(Lane)-1) - 20));
	L.Hop = FMath::Clamp(FVector::Dist(L.From,FVector(L.Entry,BeltY,Top))/600,.35,1.1);
	L.Age = 0;
	Loads[Ix]->SetRelativeLocation(FVector(From));
	Loads[Ix]->SetVisibility(true);
}

void AMountainSide::AnimateBelts(float Dt)
{
	BeltShift = FMath::Fmod(BeltShift + Dt*BeltSpeed,float(Pitch));
	for (int Lane=0; Lane<Treads.Num(); ++Lane)
		if (Treads[Lane]) Treads[Lane]->SetRelativeLocation(FMountainRun::LaneX(Lane).TransformPosition(FVector(-BeltShift,0,0)));
	for (int i=0; i<Riding.Num(); ++i)
	{
		FBeltLoad& L = Riding[i];
		if (L.Age < 0) continue;
		L.Age += Dt;
		const double A = BeltStart(L.Lane) + 8;
		const double Ride = (L.Entry-A)/BeltSpeed, Along = L.Age-L.Hop, Fall = (Along-Ride)/.3;
		if (!BeltParts[L.Lane] || Fall >= 1)
		{
			L.Age = -1;
			Loads[i]->SetVisibility(false);
			continue;
		}
		FVector P(L.Entry,BeltY,Top);
		double Size = .8;
		if (Along < 0)
		{
			const double U = L.Age/L.Hop;
			P = FMath::Lerp(L.From,P,U) + FVector(0,0,70*FMath::Sin(PI*U));
			Size = 1 - .2*U;
		}
		else if (Fall < 0) P.X -= BeltSpeed*Along;
		else
		{
			P = FVector(A-40*Fall,BeltY,Top-30*Fall*Fall);
			Size = .8 - .4*Fall;
		}
		Loads[i]->SetRelativeLocation(FMountainRun::LaneX(L.Lane).TransformPosition(P));
		Loads[i]->SetRelativeScale3D(FVector(Size));
	}
}
