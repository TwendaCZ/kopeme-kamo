#include "Kop.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"

namespace FleetVisuals
{
enum ERole { Miner, Courier, Scanner, Refiner, Mechanic, Generator, Fabricator, Demolition };
constexpr int32 RoleCount = FRobotFleet::RoleCount;
static_assert(RoleCount == Demolition + 1);

// One baked shell per drone, including its running lights. The only other
// component is a moving implement (or the independently visible payload).
void Model(int Trade, int Lane, FKit& Shell, FKit& Tool)
{
	using namespace Kop;
	const FVector X(1,0,0);
	const FLinearColor Coat = Mountain::FleetColors[Trade];
	const FLinearColor Team = Lane ? FLinearColor(1.f,.22f,.055f) : FLinearColor(.34f,.76f,1);
	const FLinearColor Glass(.007f,.019f,.035f);
	const bool bBack = Trade == Miner || Trade == Demolition;
	const int HeadX = Trade == Courier ? 10 : -5;

	// Shared language with the two tracked foremen. Twin skids, narrow visor,
	// team-coloured eyes and a short brim in the trade's enamel.
	Shell.Paint(Dark,.45f).Box({0,0,-5},{26,24,9},3);
	for (int S : {-1,1})
	{
		Shell.Paint(Coat,.35f,.036f).Box(FVector(0,13*S,-4),{24,6,9},2);
		Shell.Paint(Steel,.7f).Box(FVector(-4,13*S,-9),{12,6,3},0);
		Shell.Paint(Team,0,.62f).Box(FVector(-4,13*S,-11),{8,4,2},0);
		Shell.Paint(Cream,.15f).Box(FVector(-7,16*S,-4),{3,1,7},0);
	}
	Shell.At(FVector(HeadX,0,6),FRotator(0,bBack ? 180 : 0,0));
	Shell.Paint(Coat,.3f,.04f).Box({0,0,0},{14,22,15},3);
	Shell.Paint(Glass,.5f).Box({6,0,0},{5,20,11},2);
	Shell.Paint(Coat,.45f,.04f).Box({2,0,7},{18,24,3},1);
	for (int S : {-1,1})
		Shell.Paint(Team,0,.82f).Box(FVector(8.7,4*S,0),{1,2.4,5},0);
	Shell.At();

	switch (Trade)
	{
	case Miner:
		Shell.Paint(Dark,.7f).Cyl({2,0,-2},10,9,13,10,false,X);
		Shell.Paint(Steel,.8f).Cyl({14,0,-2},7,7,5,8,false,X);
		Shell.Paint(Warm,0,.85f).Cyl({-14,0,15},3,3,4,8,false,X);
		Tool.Paint(Dark*3,.8f).Cyl({0,0,0},9,1,20,8,false,X);
		for (int I=0; I<8; ++I)
		{
			Tool.At(FVector(2*I,0,0),FRotator(0,0,59*I))
				.Paint(I%3 ? Steel : Coat,.7f).Box(FVector(0,0,8-I*.8),{4,5,4},0);
		}
		Tool.At().Paint(Warm,0,.73f).Cyl({17,0,0},3,0,5,6,false,X);
		break;
	case Courier:
		// Open basket. The cargo drops below its rim as it empties.
		Shell.Paint(Teal,.25f).Box({-6,0,0},{19,22,5},1);
		for (int S : {-1,1})
		{
			Shell.Paint(Coat,.4f,.04f).Box(FVector(-6,10*S,5),{20,3,9},1);
			Shell.Paint(Steel,.8f).Box(FVector(-6,10*S,10),{21,4,2},0);
			Shell.Paint(Team,0,.54f).Box(FVector(-13,13*S,-4),{3,5,4},0);
			Tool.Paint(Wood,0,.13f).Rock(FVector(1,4*S,1),{7,6,6},282+S);
		}
		Shell.Paint(Dark).Box({-15,0,5},{3,21,10},0);
		Tool.Paint(Rust,0,.18f).Rock({-3,0,4},{6,7,6},31);
		break;
	case Scanner:
		// Sweeping parabolic receiver with a bright pickup at the focus.
		Shell.Paint(Steel,.8f).Cyl({9,0,-3},4,3,6,8,false);
		Tool.Paint(Coat,.5f,.06f).Cyl({0,0,0},3,11,6,10,false,X);
		Tool.Paint(Glass).Cyl({6,0,0},9,9,1,10,false,X);
		Tool.Paint(Steel,.7f).Cyl({7,0,0},1,1,6,6,false,X);
		Tool.Paint(Coat,0,.85f).Ball({14,0,0},{2,2,2},6);
		for (int S : {-1,1})
			Tool.Paint(Coat,0,.53f).Cyl({14,0,0},.65f,.14f,22,4,false,FVector(1,S*.35,0));
		break;
	case Refiner:
		// Copper crucible with a dark lip. Lift and tumble a white-hot billet.
		Shell.Paint(Rust,.7f).Cyl({13,0,-6},6,10,9,8,false);
		Shell.Paint(Dark,.7f).Cyl({13,0,3},11,11,3,8,false);
		Shell.Paint(Coat,0,.72f).Cyl({13,0,6},9,9,1,8,false);
		Tool.Paint(Yellow,.6f,.37f).Box({0,0,0},{7,12,5},1);
		Tool.Paint(Warm,0,.9f).Box({0,0,2.5},{4,8,1},0);
		break;
	case Mechanic:
		Shell.Paint(Dark,.65f).Cyl({9,0,-2},11,11,5,12,false,X);
		Shell.Paint(Coat,0,.35f).Cyl({14,0,-2},10,10,1,12,false,X);
		for (int I=0; I<5; ++I)
			Tool.At(FVector::ZeroVector,FRotator(0,0,72*I)).Paint(I ? Steel : Cream,.65f).Box({0,1,6},{3,4,7},1);
		Tool.At().Paint(Dark,.6f).Cyl({-2,0,0},4,3,6,8,false,X);
		Tool.Paint(Coat,0,.7f).Cyl({4,0,0},2,2,1,6,false,X);
		break;
	case Generator:
		// A pair of rotating copper bus bars around a luminous spindle.
		Shell.Paint(Dark).Cyl({13,0,-5},9,8,6,8,false);
		Shell.Paint(Coat,0,.63f).Cyl({13,0,1},4,4,12,6,false);
		Shell.Paint(Steel,.7f).Cyl({13,0,13},8,6,3,8,false);
		for (int S : {-1,1})
		{
			Tool.Paint(Rust,.8f).Box(FVector(0,S*7,0),{5,3,13},1);
			Tool.Paint(Coat,0,.85f).Box(FVector(0,S*8,0),{2,2,8},0);
		}
		break;
	case Fabricator:
		Shell.Paint(Steel,.8f).Box({13,0,-2},{16,19,6},1);
		Shell.Paint(Coat,.55f,.26f).Cyl({13,0,1},5,5,3,6,false);
		for (int S : {-1,1})
			Shell.Paint(Dark,.6f).Box(FVector(13,9*S,7),{4,3,16},0);
		Shell.Paint(Coat,.45f).Box({13,0,15},{10,22,4},1);
		Tool.Paint(Steel,.8f).Cyl({0,0,0},3,3,8,8,false);
		Tool.Paint(Dark,.7f).Box({0,0,0},{12,14,4},1);
		Tool.Paint(Coat,0,.5f).Box({0,0,-2},{9,10,1},0);
		break;
	case Demolition:
		Shell.Paint(Yellow,.3f).Box({10,0,0},{14,26,12},2);
		for (int I=-1; I<=1; ++I)
		{
			Shell.Paint(Dark).Cyl(FVector(15,I*8,1),4,4,5,8,false,X);
			Tool.Paint(Coat,.45f,.1f).Cyl(FVector(0,I*8,0),3,3,9,8,false,X);
			Tool.Paint(Cream,.35f).Cyl(FVector(9,I*8,0),3,0,4,6,false,X);
		}
		for (int I=-1; I<=1; ++I)
			Shell.At(FVector(10,6*I,6),FRotator(0,28,0)).Paint(Dark).Box({0,0,0},{11,3,1},0);
		Shell.At().Paint(Coat,0,.89f).Cyl({-6,0,14},3,2,4,8,false);
		break;
	}
}

void AddGoldSection(UProceduralMeshComponent* Cargo)
{
	FKit Gold;
	for (int S : {-1,1})
		Gold.Paint(Kop::Yellow,.5f,.72f).Cyl(FVector(0,3*S,6),4,0,9,5,false,FVector(.2,S*.35,1));
	Cargo->CreateMeshSection(1,Gold.V,Gold.T,Gold.N,Gold.UV,Gold.UV1,Gold.None,Gold.None,
		Gold.C,TArray<FProcMeshTangent>(),false);
	Cargo->SetMaterial(1,Cargo->GetMaterial(0));
	Cargo->SetMeshSectionVisible(1,false);
}

// Project the real ground routes onto four overhead tracks. Multiple couriers
// can share one delivery point: keep a short queue instead of stacking meshes.
void QueueCouriers(const FRobotFleet& Fleet, double FaceX, double* X)
{
	const int Count = FMath::Min(Fleet.Routes.Num(),Fleet.Cap(Courier));
	for (int Track=0; Track<4; ++Track)
	{
		int Order[FRobotFleet::MaxUnits];
		int N = 0;
		for (int I=Track; I<Count; I+=4)
		{
			X[I] = Fleet.Routes[I].Pos.X;
			int J = N++;
			while (J && X[Order[J-1]] > X[I])
			{
				Order[J] = Order[J-1];
				--J;
			}
			Order[J] = I;
		}
		double Next = Mountain::Counter+45.;
		for (int J=0; J<N; ++J)
		{
			double& Here = X[Order[J]];
			Here = FMath::Max(Here,Next);
			Next = Here+45.;
		}
		Next = FaceX-56.;
		for (int J=N-1; J>=0; --J)
		{
			double& Here = X[Order[J]];
			Here = FMath::Min(Here,Next);
			Next = Here-45.;
		}
	}
}

void Operate(UProceduralMeshComponent* Tool, int Trade, float Time, float Step, float Heat)
{
	const float Stroke = FMath::Sin(6.f*Time);
	switch (Trade)
	{
	case Miner:
		Tool->SetRelativeLocation(FVector(17+2*Stroke,0,-2));
		Tool->AddRelativeRotation(FRotator(0,0,Step*520));
		break;
	case Scanner:
		Tool->SetRelativeLocationAndRotation(FVector(9,0,3),
			FRotator(16+12*FMath::Cos(3.f*Time),35*FMath::Sin(2.f*Time),0));
		break;
	case Refiner:
		Tool->SetRelativeLocationAndRotation(FVector(13,0,8+6*FMath::Abs(Stroke)),FRotator(Stroke*42,0,0));
		break;
	case Mechanic:
		Tool->SetRelativeLocation(FVector(17,0,-2));
		Tool->AddRelativeRotation(FRotator(0,0,Step*(135+Heat*6)));
		break;
	case Generator:
		Tool->SetRelativeLocation(FVector(13,0,7));
		Tool->AddRelativeRotation(FRotator(0,Step*195,0));
		break;
	case Fabricator:
		Tool->SetRelativeLocation(FVector(13,0,6+4*FMath::Abs(Stroke)));
		break;
	case Demolition:
		Tool->SetRelativeLocation(FVector(16+4*Stroke,0,1));
		break;
	}
}

void Show(UProceduralMeshComponent* P, bool bShow)
{
	if (P && P->IsVisible()!=bShow) P->SetVisibility(bShow);
}

int BayFor(int Trade, int Index)
{
	if (Trade==Miner) return Index/2;
	const bool bOdd = Trade==Scanner || Trade==Fabricator || Trade==Generator;
	return 2*(Index/2)+(bOdd ? 1 : 0);
}

bool AtFace(int Trade)
{
	return Trade==Miner || Trade==Demolition || Trade==Scanner;
}

bool Working(const FMountainRun& Run, int Trade, bool bRoom)
{
	const FRobotFleet& Fleet = Run.Fleet;
	if (!Fleet.Enabled[Trade] || (AtFace(Trade) && (Run.Outside() || Run.Blocked(Run.FleetLane)))) return false;
	switch (Trade)
	{
	case Miner:
	case Demolition: return bRoom;
	case Refiner: return Fleet.Polish<100;
	case Scanner: return Fleet.Scan<100;
	case Fabricator: return Fleet.Fabrication<100;
	default: return true;
	}
}
}

void AMountainSide::BuildFleet()
{
	if (!Cave || GetNetMode()==NM_DedicatedServer) return;
	// Reserve stable slots by role. Their sum exceeds the whole-fleet budget.
	int Slots = 0;
	for (int Trade=0; Trade<FRobotFleet::RoleCount; ++Trade) Slots += Run.Fleet.Cap(Trade);
	FleetBodies.SetNumZeroed(Slots);
	FleetTools.SetNumZeroed(Slots);
}

void AMountainSide::AnimateFleet(float Dt)
{
	using namespace FleetVisuals;
	if (!Cave || GetNetMode()==NM_DedicatedServer) return;
	if (FleetBodies.IsEmpty()) BuildFleet();
	const FRobotFleet& Fleet = Run.Fleet;
	if (Fleet.Counts.Num()!=RoleCount || Fleet.Enabled.Num()!=RoleCount || Fleet.Tiers.Num()!=RoleCount) return;
	if (!Fleet.Total())
	{
		if (VisualEpoch>=0)
		{
			for (auto* P : FleetBodies) Show(P,false);
			for (auto* P : FleetTools) Show(P,false);
			VisualEpoch = -1;
		}
		return;
	}
	const bool bReset = VisualEpoch!=Run.Escapes;
	VisualEpoch = Run.Escapes;
	const double FaceX = Run.FaceAt(Run.FleetLane);
	const FTransform Gallery = FMountainRun::LaneX(Run.FleetLane);
	const float Now = GetWorld()->GetTimeSeconds();
	const float Blend = FMath::Min(1.f,Dt*16.f);
	const float Drive = Fleet.Boost>0 ? 1.75f : 1.f;
	const bool bRoom = Run.Dirt.Num()<Mountain::MaxLoose-4 && Run.Bag(-1)<Mountain::GroundLimit-4;
	const int Capacity = FMath::Max(1,Fleet.CargoCap());
	double RouteX[FRobotFleet::MaxUnits] = {};
	QueueCouriers(Fleet,Mountain::Face(Run.Dug),RouteX);

	// Reserve two heights on each side. Shrink the formation only if the
	// occupied bays would overlap in a short gallery. Leave the old rig room.
	int FrontBays = 0, RearBays = 0;
	for (int Trade=0; Trade<RoleCount; ++Trade)
	{
		if (Trade==Courier || !Fleet.Counts[Trade]) continue;
		int& Bays = AtFace(Trade) ? FrontBays : RearBays;
		Bays = FMath::Max(Bays,BayFor(Trade,Fleet.Counts[Trade]-1)+1);
	}
	const double Rear = -240.;
	const double Scale = FMath::Clamp((FaceX-120.)/(FMath::Max(1,FrontBays)*62.),.45,1.);
	const double Spacing = 62.*Scale;
	APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this,0);
	const FVector Eye = Camera ? Mountain::WorldPoint(Camera->GetCameraLocation(),Team) : FVector::ZeroVector;
	FVector Look = Camera ? Camera->GetCameraRotation().Vector() : FVector::ZeroVector;
	if (Team) { Look.X = -Look.X; Look.Y = -Look.Y; }
	const FVector Aim = Run.HasVein() ? Run.VeinCenter()-Eye : FVector::ZeroVector;
	const double AimLengthSq = Aim.SizeSquared();

	int Slot = 0;
	int BuildsLeft = 6; // Amortize a late join into an already full mine.
	for (int Trade=0; Trade<RoleCount; ++Trade)
	{
		const bool bCutting = AtFace(Trade);
		const bool bPowered = Working(Run,Trade,bRoom);
		const float Step = bPowered ? Dt*Drive*(1+.08f*Fleet.Tiers[Trade]) : 0.f;
		for (int I=0; I<Fleet.Cap(Trade); ++I, ++Slot)
		{
			auto*& Body = FleetBodies[Slot];
			auto*& Tool = FleetTools[Slot];
			if (I>=Fleet.Counts[Trade] || (Trade==Courier && !Fleet.Routes.IsValidIndex(I)))
			{
				Show(Body,false);
				Show(Tool,false);
				continue;
			}

			const int S = I%2 ? -1 : 1;
			const float Time = bPowered ? Now+I*.71f+Trade*1.23f : 0.f;
			const float Wave = bPowered ? FMath::Sin(3.f*Time) : 0.f;
			const double Bob = bPowered ? Wave*Drive*1.65 : -5.;
			const bool bHigh = Trade==Miner || Trade==Mechanic || Trade==Generator;
			const int Bay = BayFor(Trade,I);
			const double Front = FaceX-(bHigh ? 8.+38.*Scale : 188.);
			const double Size = Trade==Courier ? .94 : bCutting ? FMath::Max(.6,Scale) : 1.;
			const bool bSnap = bReset || !Body || !Body->IsVisible();
			FVector P(bCutting ? Front-Bay*Spacing : Rear-Bay*62., S*(bCutting ? 158. : bHigh ? 130. : 172.), (bCutting ? (bHigh ? 228. : 60.) : bHigh ? 248. : 216.)+Bob);
			FRotator R(Wave*2,Trade==Miner || Trade==Demolition ? 0 : -90*S,Wave*3);
			if (Trade==Courier)
			{
				const FFleetRoute& Route = Fleet.Routes[I];
				P = FVector(RouteX[I],S*((I/2)%2 ? 80. : 27.)+Route.Pos.Y*.015,227.+Bob);
				R.Yaw = Route.bReturning ? 180. : 0.;
				if (FMath::Abs(Route.Pos.Y) > 240.)
				{
					P = FVector(60.+(Route.Pos.X-60.)*.015+S*((I/2)%2 ? 80. : 27.),Route.Pos.Y,227.+Bob);
					R.Yaw += Route.Pos.Y < 0 ? -90. : 90.;
				}
				if (!bSnap)
				{
					const FVector Prev = Body->GetRelativeLocation();
					P = Prev+(P-Prev)*Blend;
					const double Heading = Body->GetRelativeRotation().Yaw;
					double Turn = R.Yaw-Heading;
					if (Turn>180.) Turn -= 360.;
					if (Turn< -180.) Turn += 360.;
					R.Yaw = Heading+Turn*Blend;
				}
			}
			else if (bCutting && bPowered) P.X += Wave*2*Scale;
			if (!bPowered) R.Pitch = -10;
			if (bCutting)
			{
				P = Gallery.TransformPosition(P);
				R = (Gallery.GetRotation()*R.Quaternion()).Rotator();
			}

			if (!Body)
			{
				if (!BuildsLeft) continue;
				--BuildsLeft;
				FKit Shell, Implement;
				Model(Trade,Team,Shell,Implement);
				Body = Kop::Make(this,Cave,Shell,P);
				Tool = Kop::Make(this,Body,Implement);
				Body->SetCastShadow(false);
				Tool->SetCastShadow(false);
				if (Trade==Courier) AddGoldSection(Tool);
			}
			// A jumping miner can reach the overhead tracks. Open a local gap
			// around the camera and along the shot to the live gold target.
			// Also skip transform propagation for the army behind the viewer.
			const FVector Delta = P-Eye;
			const double Along = AimLengthSq>1. ? FMath::Clamp(FVector::DotProduct(Delta,Aim)/AimLengthSq,0.,1.) : 0.;
			if (Camera && (FVector::DotProduct(Delta,Look)<-65. || Delta.SizeSquared()<62.*62. ||
				(Delta-Aim*Along).SizeSquared()<48.*48.))
			{
				Show(Body,false);
				Show(Tool,false);
				continue;
			}
			Show(Body,true);
			Body->SetRelativeScale3D(FVector(Size));
			Body->SetRelativeLocationAndRotation(P,R);
			if (Trade==Courier)
			{
				const FFleetRoute& Route = Fleet.Routes[I];
				Show(Tool,Route.Load>0);
				if (!Route.Load) continue;
				if (Tool->IsMeshSectionVisible(1)!=(Route.Gold>0)) Tool->SetMeshSectionVisible(1,Route.Gold>0);
				Tool->SetRelativeLocation(FVector(-6,0,5.+6.*Route.Load/Capacity));
			}
			else
			{
				Show(Tool,true);
				Operate(Tool,Trade,Time,Step,Fleet.Heat);
			}
		}
	}
}
