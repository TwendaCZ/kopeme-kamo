#include "Kop.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"

namespace
{
int32 GalleryLayer(double X)
{
	int32 Layer = 0;
	for (const FMountainSeam& Seam : Mountain::Seams)
		if (X >= Mountain::Face(Seam.Threshold)) ++Layer;
	return Layer;
}

FLinearColor GalleryRock(int32 Layer, bool bBand)
{
	if (!Layer) return bBand ? FLinearColor(.47f,.24f,.105f) : FLinearColor(.34f,.15f,.065f);
	const FLinearColor Mineral = Mountain::Seams[Layer-1].Tint;
	return FLinearColor(.08f,.082f,.095f) + Mineral*(bBand ? .41f : .19f);
}

// Four pointed shards form a glint when viewed down the tunnel.
void OreGlint(FKit& K, FVector P, float Size)
{
	K.Paint(FLinearColor(1.f,.94f,.57f),0,1);
	for (int S : {-1,1})
	{
		K.Cyl(P,Size*.22f,0,Size,4,false,FVector(0,0,S));
		K.Cyl(P,Size*.22f,0,Size*.68f,4,false,FVector(0,S,0));
	}
}

void OreCluster(FKit& K)
{
	// The dark matrix anchors the tips across the full range of wall indentations.
	K.Paint(Kop::Dark*2,.24f).Rock({15,0,0},{46,32,28},742);
	auto Shard = [&](FVector P, FVector Direction, float Radius, float Length)
	{
		const FVector Axis = Direction.GetSafeNormal();
		K.Paint(FLinearColor(1.f,.43f,.015f),.65f,.56f)
			.Cyl(P,Radius,Radius*.84f,Length,6,false,Axis);
		K.Paint(FLinearColor(1.f,.8f,.14f),.45f,.97f)
			.Cyl(P+Axis*Length,Radius*.84f,0,Radius*1.35f,6,false,Axis);
	};
	Shard({-11,0,-6},{-1,0,.37},11,27);
	Shard({-8,-10,-6},{-1,-.46,.13},8,25);
	Shard({-7,10,-8},{-1,.38,.55},9,26);
	Shard({-9,-3,-9},{-1,.17,-.41},7,22);
	Shard({-9,-6,7},{-1,-.28,.6},6,21);
	OreGlint(K,{-38,-17,17},9);
	OreGlint(K,{-36,19,-12},6);
	// Shallow relief keeps the tips close to the actual hit plane at oblique angles.
	for (int32 I=0; I<K.V.Num(); ++I)
	{
		if (K.V[I].X >= 0) continue;
		K.V[I].X *= .48;
		FVector& N = K.N[I];
		N = FVector(N.X/.48,N.Y,N.Z).GetSafeNormal();
	}
}
}

void AMountainSide::BeginPlay()
{
	Super::BeginPlay();
	// Geometry, robots and collision share one lane-local coordinate system.
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	using namespace Kop;
	Cave->SetWorldLocationAndRotation(Mountain::WorldPoint(FVector::ZeroVector,Lane),FRotator(0,Lane ? 180 : 0,0));
	auto Block = [this](FVector P, FVector Size)
	{
		UBoxComponent* B = NewObject<UBoxComponent>(this);
		B->SetupAttachment(Cave);
		B->SetRelativeLocation(P);
		B->InitBoxExtent(Size*.5);
		B->SetCollisionProfileName(TEXT("BlockAll"));
		B->RegisterComponent();
		return B;
	};
	auto Light = [this](FVector P, FLinearColor C, float Power)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(Cave);
		L->SetRelativeLocation(P);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(Power);
		L->SetAttenuationRadius(740);
		L->SetLightColor(C);
		L->SetCastShadows(false);
		L->RegisterComponent();
	};

	FKit K;
	const FLinearColor Slate(.115f,.135f,.16f), Ice(.34f,.76f,1);
	auto Solid = [&](FVector P, FVector Size, FLinearColor C)
	{
		Block(P,Size);
		K.Paint(C).Box(P,Size,0);
	};
	Solid({2115,0,-25},{4870,700,50},WoodDark);
	Solid({1915,0,350},{4470,700,60},Slate);

	Block({4530,0,180},{50,700,400});
	FRandomStream Rand(9387);
	for (int Side : {-1,1})
	{
		Solid(FVector(2115,Side*315,160),{4870,60,350},Slate);
		for (int x=-300; x<4140; x+=92)
		{
			const int32 Layer = GalleryLayer(x);
			const FLinearColor Base = Layer ? GalleryRock(Layer,false) : Slate;
			const double Band = 150 + 61*FMath::Sin(x*.008+Side);
			for (int z=0; z<360; z+=80)
				K.Paint((FMath::Abs(z-Band)<46 ? GalleryRock(Layer,true) : Base)*Rand.FRandRange(.6f,1.4f))
					.Rock(FVector(x,Side*305,z+Rand.RandRange(-20,20)),{105,65,84},Rand.RandRange(1,9999));
			K.Paint(Base*.8f).Rock(FVector(x,Side*195,347),{120,160,82},x);
			K.Paint(WoodDark).Rock(FVector(x,Side*240,0),{60,50,24},x);
		}
		for (int x=-200; x<4140; x+=540)
		{
			K.Paint(Wood).Box(FVector(x,Side*236,145),{25,25,290},4);
			K.Paint(Steel,.7f).Box(FVector(x,Side*236,65),{27,27,22});
			K.Paint(Warm,0,4).Cyl(FVector(x,Side*214,210),7,7,23);
			K.Paint(Dark).Box(FVector(x,Side*219,235),{26,32,5});
			if (Side == 1) K.Paint(Wood).Box(FVector(x,0,282),{28,500,24});
		}
		K.Paint(Steel,.7f).Box(FVector(1940,Side*80,1),{4520,6,3},1);
	}
	for (int x=-200; x<4140; x+=540)
		Light(FVector(x,65,214),x%1080 == 340 ? Ice : Warm,36);
	for (int x=-230; x<4130; x+=85)
		K.Paint(Wood).Box(FVector(x,0,0),{19,196,3},1);

	// Paired crystal outcrops mark each layer on the way back to the counter.
	for (const FMountainSeam& Seam : Mountain::Seams)
	{
		const double X = Mountain::Face(Seam.Threshold)-36;
		for (int Side : {-1,1})
		{
			for (int i=0; i<17; ++i)
			{
				const FVector Start(X+Rand.RandRange(-72,72),Side*265,Rand.RandRange(10,168));
				const FVector Axis = FVector(Rand.FRandRange(-.4f,.4f),-Side*.7f,1).GetSafeNormal();
				const float Len = Rand.FRandRange(42.f,91.f);
				const float Radius = Rand.FRandRange(6.f,18.f);
				K.Paint(Seam.Tint*Rand.FRandRange(.5f,1.f),.24f,.33f).Cyl(Start,Radius,Radius*.8f,Len,5,false,Axis);
				K.Paint(Seam.Tint,.14f,.72f).Cyl(Start+Axis*Len,Radius*.8f,.2f,Radius*1.6f,5,false,Axis);
			}
		}
	}

	// Brass weigh station, turquoise illuminated rim and matching return markers.
	if (!Lane)
	{
		Solid({-320,0,52},{106,205,104},Teal);
		K.Paint(Dark).Box({-320,0,108},{115,220,10});
		K.Paint(Ice,0,2).Box({-320,0,115},{118,224,4});
		K.Paint(Steel,.7f).Cyl({-320,0,117},32,47,19);
	}
	const FLinearColor TeamColor = Lane ? FLinearColor(1.f,.22f,.055f) : Ice;
	for (int i=0; i<5; ++i) K.Paint(TeamColor,0,.7f).Box(FVector(-262,i*30-60,61),{6,14,55});
	Light({-170,0,180},TeamColor,48);
	// Coloured posts distinguish the two lanes from the central counter.
	for (int side : {-1,1})
	{
		K.Paint(TeamColor,0,.82f).Box(FVector(-120,side*217,220),{28,18,114},5);
		for (int j=0; j<3; ++j)
			K.At(FVector(-135+j*36,side*220,255),FRotator::ZeroRotator)
				.Paint(TeamColor,0,.88f).Box({0,0,0},{22,11,15},2);
		K.At();
	}
	for (int x=75; x<4100; x+=280)
		for (int side : {-1,1})
			K.At(FVector(x,side*12,4),FRotator(0,side*34,0)).Paint(TeamColor,0,1.1f).Box(FVector::ZeroVector, {46,6,2},0);
	K.At();

	// The chequered strip spans the exact finish plane on both sides.
	for (int side : {-1,1})
	{
		K.Paint(Dark).Box(FVector(Mountain::Exit,side*236,134),{24,32,268},4);
		K.Paint(TeamColor,0,1).Box(FVector(Mountain::Exit-14,side*236,134),{4,13,258},1);
	}
	for (int i=0; i<24; ++i)
		for (int j=0; j<2; ++j)
		{
			const bool bWhite = (i+j)%2==0;
			K.Paint(bWhite ? Cream : Dark,0,bWhite ? .78f : .03f)
				.Box(FVector(Mountain::Exit,-230+i*20,252+j*20),{13,20,20},0)
				.Box(FVector(Mountain::Exit-10+j*20,-230+i*20,3),{20,20,2},0);
		}

	// Sunset through a saddle in the far ridge, a glacial lake and firs on the near bank.
	const FLinearColor Snow(.81f,.93f,1.f), Pine(.025f,.15f,.14f);
	K.Paint(Ice,0,1).Box({6900,0,800},{40,6200,3400});
	K.Paint(FLinearColor(1.f,.72f,.42f),0,1).Box({6860,0,-140},{24,6200,1080});
	K.Paint(FLinearColor(1.f,.92f,.63f),0,1).Ball({6590,85,442},{145,145,145},24);
	for (int Row : {0,1})
	{
		for (int i=-6; i<=6; ++i)
		{
			const int Y = i*408 + Row*110;
			const FVector Foot(6020-Row*700+Rand.RandRange(-95,95),Y,-420);
			const float H = i == 0 ? 610.f-Row*240.f : Rand.FRandRange(850,1250)-Row*320;
			const FVector Axis = FVector(.04,Rand.FRandRange(-.16f,.16f),1).GetSafeNormal();
			const FLinearColor Ridge = Row ? FLinearColor(.07f,.17f,.25f) : FLinearColor(.27f,.41f,.59f);
			K.Paint(Ridge,0,.56f).Cyl(Foot,575,116,H*.8f,7,false,Axis);
			K.Paint(Snow,0,.86f).Cyl(Foot+Axis*(H*.8f),116,0,H*.2f,7,false,Axis);
		}
	}
	K.Paint(FLinearColor(.09f,.48f,.65f),0,.77f).Box({5350,0,-89},{1850,4400,30});
	for (int i=0; i<26; ++i)
		K.Paint(Snow,0,.88f).Box(FVector(Rand.RandRange(4600,5600),Rand.RandRange(-410,410),-73),{6,74,1},0);
	for (int Side : {-1,1})
	{
		K.Paint(Snow,0,.68f).Rock(FVector(4480,Side*386,-70),{300,292,112},314+Side);
		K.Paint(Snow,0,.65f).Rock(FVector(4520,Side*706,-88),{340,300,116},403+Side);
		for (int i=0; i<9; ++i)
		{
			const FVector Root(Rand.RandRange(4440,4650),Side*(215+63*i),-86);
			const float H = Rand.FRandRange(170,368);
			K.Paint(WoodDark).Cyl(Root,11,6,H*.8f,7,false);
			for (int j=0; j<3; ++j)
			{
				const FVector Crown = Root + FVector(0,0,H*(.34+.16*j));
				const float R = H*(.21f-.036f*j);
				K.Paint(Pine,0,.37f).Cyl(Crown,R,0,H*.35f,8,false);
				K.Paint(Snow,0,.72f).Cyl(Crown+FVector(0,0,H*.065),R*.91f,0,H*.31f,8,false);
			}
		}
	}
	Light({4330,0,245},Ice,110);
	Make(this,Cave,K);

	Face = Block({420,0,160},{80,590,340});
	FKit Back;
	Back.Paint(Slate*.58f).Box({24,0,0},{34,620,370});
	Make(this,Face,Back);
	FKit Empty, Gold;
	for (int y=-280; y<=280; y+=40)
		for (int z=-160; z<=160; z+=40)
			Stones.Add(Make(this,Face,Empty,FVector(-24,y,z)));
	OreCluster(Gold);
	Vein = Make(this,Cave,Gold);
	BuildBots();
	if (GetNetMode()!=NM_DedicatedServer) BuildFleet();
	Refresh();
}

void AMountainSide::BuildBots()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	using namespace Kop;
	const FLinearColor Mint(.22f,1.f,.82f);
	const FVector Forward(1,0,0);
	// Shared tracked chassis. The drill operator looks back down the tunnel.
	auto Chassis = [&](FKit& K, FLinearColor Coat, int Look)
	{
		K.Paint(Dark).Box({0,0,21},{76,50,18},5);
		K.Paint(Coat,.3f).Box({0,0,32},{86,66,12},4);
		for (int S : {-1,1})
		{
			const FVector Axis(0,S,0);
			K.Paint(Dark).Box(FVector(0,27*S,14),{82,16,28},10);
			for (int X : {-26,0,26})
			{
				K.Paint(Steel,.7f).Cyl(FVector(X,34*S,14),10,10,2,10,false,Axis);
				K.Paint(Coat,.4f).Cyl(FVector(X,36*S,14),6,5,3,6,false,Axis);
			}
			for (int X=-30; X<=30; X+=10)
				K.Paint(Dark*2).Box(FVector(X,27*S,3),{6,17,5},1);
			K.Paint(Warm,0,.8f).Box(FVector(43,24*S,32),{3,10,5});
			K.Paint(Red,0,.6f).Box(FVector(-43,24*S,32),{3,10,5});
		}
		K.At(FVector(28*Look,0,38),FRotator(0,Look<0 ? 180 : 0,0));
		K.Paint(Steel,.7f).Cyl({0,0,0},10,9,21);
		K.Paint(Coat,.25f).Box({0,0,30},{30,49,32},7);
		K.Paint(Dark).Box({13,0,30},{9,43,23},4);
		for (int S : {-1,1})
		{
			K.Paint(Mint,0,1).Ball(FVector(18,9*S,31),{2,3,6},10);
			K.Paint(Steel,.6f).Cyl(FVector(0,23*S,31),8,7,5,10,false,FVector(0,S,0));
		}
		K.Paint(Yellow).Box({2,0,46},{40,55,6},2);
		K.Paint(Yellow).Ball({0,0,47},{16,23,11},12,false);
		K.Paint(Dark).Cyl({11,0,52},7,7,7,10,false,Forward);
		K.Paint(Warm,0,1).Cyl({18,0,52},5,5,2,10,false,Forward);
		K.At();
	};

	FKit Rig, Bit;
	Chassis(Rig,Yellow,-1);
	Rig.Paint(Yellow,.3f).Box({15,0,55},{48,51,40},6);
	for (int S : {-1,1})
		for (int X=0; X<=27; X+=9)
			Rig.At(FVector(X,S*25,56),FRotator(20,0,0)).Paint(Dark).Box({0,0,0},{5,3,21},1);
	Rig.At().Paint(Dark).Cyl({36,0,56},20,20,10,12,false,Forward);
	Rig.Paint(Steel,.8f).Cyl({46,0,56},12,12,16,12,true,Forward);
	Digger = Make(this,Cave,Rig);
	Bit.Paint(Dark*3,.65f).Cyl({0,0,0},18,1,55,12,false,Forward);
	// Two tapered helical rows of carbide teeth.
	for (int Row : {0,180})
		for (int I=0; I<24; ++I)
		{
			const double Radius = 18.-I*.67;
			Bit.At(FVector(I*2,0,0),FRotator(0,0,Row+I*32))
				.Paint(I%6 == 0 ? Yellow : Steel,.65f)
				.Box(FVector(0,0,Radius),FVector(4,Radius*.62+2,Radius*.52+2),1);
		}
	Auger = Make(this,Digger,Bit,{54,0,56});

	FKit Truck, Load;
	Chassis(Truck,Teal,1);
	Truck.Paint(Dark).Box({-12,0,39},{57,59,5});
	for (int S : {-1,1})
	{
		Truck.Paint(Teal,.25f).Box(FVector(-12,29*S,53),{59,5,30});
		Truck.Paint(Teal,.25f).Box(FVector(-12+27*S,0,53),{5,55,30});
		Truck.Paint(Steel,.6f).Box(FVector(-12,29*S,68),{61,7,4},1);
		for (int X : {-30,-12,6})
			Truck.Paint(Cream).Box(FVector(X,32*S,53),{4,3,26},1);
	}
	Hauler = Make(this,Cave,Truck,CartPos);
	for (int X : {-12,10})
		for (int Y : {-11,11})
			Load.Paint(Wood,0,.32f).Rock(FVector(X,Y,0),{13,14,14},133+X+Y*2);
	Load.Paint(Rust,0,.45f).Rock({0,0,12},{15,15,12},541);
	Load.Paint(Mint,0,.8f).Cyl({0,0,23},4,0,7,5);
	Cargo = Make(this,Hauler,Load,{-12,0,50});
}

void AMountainSide::AnimateBots(float Dt)
{
	if (!Digger || !Hauler) return;
	const float Time = GetWorld()->GetTimeSeconds();
	if (bAugerRunning)
	{
		const float Stroke = 54.f + 5.f*FMath::Sin(Time*13.f);
		Auger->SetRelativeLocation(FVector(Stroke,0,56));
		Auger->AddRelativeRotation(FRotator(0,0,Dt*(380+55*Run.Drill)));
	}

	if (Run.Cart <= 0) return;
	const FVector Here = Hauler->GetRelativeLocation();
	const FVector Delta = CartPos - Here;
	const double Blend = FMath::Min(1.f,Dt*14.f);
	Hauler->SetRelativeLocation(Here + Delta*Blend);
	if (Delta.Size2D() > 2)
	{
		const double Heading = Hauler->GetRelativeRotation().Yaw;
		const double Target = FMath::Atan2(Delta.Y,Delta.X)*180./PI;
		double Turn = Target-Heading;
		if (Turn > 180) Turn -= 360;
		if (Turn < -180) Turn += 360;
		Hauler->SetRelativeRotation(FRotator(1.5f*FMath::Sin(Time*18.f),Heading+Turn*Blend,0));
	}
	else Hauler->SetRelativeRotation(FRotator(0,Hauler->GetRelativeRotation().Yaw,0));
}

void AMountainSide::Refresh()
{
	if (!Face) return;
	if (Digger && Hauler)
	{
		const bool bDrill = Run.Drill > 0 && !Run.Outside();
		Digger->SetVisibility(bDrill);
		Auger->SetVisibility(bDrill);
		Digger->SetRelativeLocation(FVector(Mountain::Face(Run.Dug)-100,-155,0));
		bAugerRunning = bDrill && !Run.bDrillPaused && Run.Dirt.Num() < Mountain::MaxLoose - 4
			&& Run.Bag(-1) < Mountain::GroundLimit - 4;
		if (!bAugerRunning) Auger->SetRelativeLocation(FVector(46,0,56));

		Hauler->SetVisibility(Run.Cart > 0);
		if (!Run.Cart) Hauler->SetRelativeLocation(FVector(-190,100,0));
		const int Count = Run.Cart > 0 ? Run.Bag(Mountain::HaulerId) : 0;
		Cargo->SetVisibility(Count > 0);
		if (Count > 0)
		{
			const float Fill = float(Count)/Run.CartCapacity();
			Cargo->SetRelativeLocation(FVector(-12,0,49+22*Fill));
		}
	}
	// Selling the first load can reveal the target without advancing the face.
	const FVector TargetPos = Run.HasVein() ? Run.VeinCenter() : FVector::ZeroVector;
	const bool bVeinMoved = Vein && Vein->GetRelativeLocation() != TargetPos;
	if (Vein)
	{
		Vein->SetVisibility(Run.HasVein());
		Vein->SetRelativeScale3D(FVector(1.,Run.Crew.Radius()/38.,Run.Crew.Radius()/38.));
		if (bVeinMoved) Vein->SetRelativeLocation(TargetPos);
	}
	if (RenderedDug != Run.Dug || bVeinMoved || RenderedRadius!=Run.Crew.Radius())
	{
		const bool bOpeningChanged = RenderedDug<0 || (RenderedDug==Mountain::Goal)!=Run.Outside();
		RenderedRadius = Run.Crew.Radius();
		RenderedDug = Run.Dug;
		const double FaceX = Mountain::Face(Run.Dug);
		const int32 Layer = GalleryLayer(FaceX);
		Face->SetRelativeLocation(FVector(FaceX+40,0,160));
		if (bOpeningChanged)
		{
			Face->SetVisibility(!Run.Outside(),true);
			Face->SetCollisionEnabled(Run.Outside() ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
		}
		for (auto* S : Stones)
		{
			FVector P = S->GetRelativeLocation();
			if (Layer != RenderedLayer)
			{
				// Stable facets as we dig. Only the mineral bands change between strata.
				const int32 Seed = 1 + int32(P.Y+280)*10 + int32(P.Z+160)/40;
				const double Band = FMath::Sin(.035*P.Z+.011*P.Y+Layer);
				const float Shade = .68f + .66f*Kop::Hash(Seed,Layer,0,316);
				FKit Tile;
				Tile.Paint(GalleryRock(Layer,Band>.64)*Shade).Rock(FVector::ZeroVector,{31,38,38},Seed);
				S->CreateMeshSection(0,Tile.V,Tile.T,Tile.N,Tile.UV,Tile.UV1,Tile.None,Tile.None,
					Tile.C,TArray<FProcMeshTangent>(),false);
			}
			P.X = -24;
			const double Stratum = (FaceX-380.)/320.;
			const double Ripple = FMath::Sin(Stratum + P.Y*.04 + P.Z*.02);
			P.X += 5*Ripple;
			if (Run.HasVein())
			{
				const double D = FVector2D(P.Y-TargetPos.Y,P.Z+160-TargetPos.Z).Size();
				P.X += FMath::Clamp(46.+(RenderedRadius-38)*.65-D*.65,0.,26.);
			}
			for (const FVector& Cut : Run.Cuts)
			{
				const double D = FVector2D(P.Y-Cut.Y,P.Z+160-Cut.Z).Size();
				P.X += FMath::Max(0., Cut.X - D*.48);
			}
			P.X = FMath::Min(P.X, 19.);
			if (FMath::Abs(P.X-S->GetRelativeLocation().X)>.1) S->SetRelativeLocation(P);
		}
		RenderedLayer = Layer;
	}
	int NormalCount = 0, GoldCount = 0;
	for (const FMountainClod& D : Run.Dirt)
	{
		if (D.Carrier >= 0) continue;
		auto& Pool = D.bGold ? Nuggets : Pieces;
		int& Index = D.bGold ? GoldCount : NormalCount;
		if (Index >= Pool.Num())
		{
			FKit K;
			if (D.bGold)
			{
				K.Paint(FLinearColor(1.f,.48f,.02f),.7f,.63f).Rock({0,0,0},{20,17,15},Index+13);
				K.Paint(FLinearColor(1.f,.79f,.14f),.5f,.92f).Rock({-7,4,10},{12,10,9},Index+56);
				OreGlint(K,{-5,1,29},9);
			}
			else
			{
				K.Paint(Kop::Wood,0,.48f).Rock(FVector::ZeroVector,{19,17,15},Index+13);
				K.Paint(FLinearColor(.34f,.76f,1.f),0,.8f).Cyl({0,0,24},0,4,6,5,false);
			}
			Pool.Add(Kop::Make(this,Cave,K));
		}
		Pool[Index]->SetRelativeLocation(D.Pos);
		Pool[Index++]->SetVisibility(true);
	}
	while (NormalCount < Pieces.Num()) Pieces[NormalCount++]->SetVisibility(false);
	while (GoldCount < Nuggets.Num()) Nuggets[GoldCount++]->SetVisibility(false);
}
