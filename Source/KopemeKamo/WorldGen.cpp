#include "Kop.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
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
	Cave->SetWorldLocationAndRotation(Mountain::WorldPoint(FVector::ZeroVector,Team),FRotator(0,Team ? 180 : 0,0));
	if (!Team)
	{
		// Fixed exposure. Without it the engine default overexposes the whole tunnel.
		UPostProcessComponent* Post = NewObject<UPostProcessComponent>(this);
		Post->SetupAttachment(Cave);
		Post->bUnbound = true;
		FPostProcessSettings& S = Post->Settings;
		S.bOverride_AutoExposureMethod = true; S.AutoExposureMethod = AEM_Manual;
		S.bOverride_AutoExposureApplyPhysicalCameraExposure = true; S.AutoExposureApplyPhysicalCameraExposure = false;
		S.bOverride_AutoExposureBias = true; S.AutoExposureBias = -.9f;
		S.bOverride_BloomIntensity = true; S.BloomIntensity = .55f;
		S.bOverride_VignetteIntensity = true; S.VignetteIntensity = .45f;
		S.bOverride_AmbientOcclusionIntensity = true; S.AmbientOcclusionIntensity = .8f;
		S.bOverride_AmbientOcclusionRadius = true; S.AmbientOcclusionRadius = 120;
		S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(1.12, 1.12, 1.12, 1);
		S.bOverride_ColorContrast = true; S.ColorContrast = FVector4(1.06, 1.06, 1.06, 1);
		S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = 0;
		Post->RegisterComponent();
	}
	int32 BlockIx = 0;
	auto Block = [this,&BlockIx](FVector P, FVector Size)
	{
		// Same name on every machine: players stand on these, so movement must be able to refer to them over the network.
		UBoxComponent* B = NewObject<UBoxComponent>(this,*FString::Printf(TEXT("Block%d"),BlockIx++));
		B->SetNetAddressable();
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
		return L;
	};

	FKit K;
	const FLinearColor Slate(.115f,.135f,.16f), Ice(.34f,.76f,1);
	auto Solid = [&](FVector P, FVector Size, FLinearColor C)
	{
		Block(P,Size);
		K.Paint(C).Box(P,Size,0);
	};
	// The base reaches back to the gate at -1800, side galleries leave at X = 60.
	Solid({1360,0,-25},{6320,700,50},WoodDark);
	Solid({1160,0,350},{5920,700,60},Slate);
	if (!Team)
	{
		// One shared wall with a gate. It opens for a race, so rivals can visit.
		for (int S : {-1,1}) Solid(FVector(Mountain::Pivot,S*225,160),{60,250,350},Slate);
		Solid(FVector(Mountain::Pivot,0,285),{60,200,100},Slate);
		Block({Mountain::Pivot,0,-25},{80,200,50});
		K.Paint(WoodDark).Box({Mountain::Pivot,0,-25},{80,200,50},0);
		BackDoor = Block({Mountain::Pivot,0,117},{44,200,236});
		FKit Door;
		Door.Paint(Steel*.5f,.6f).Box({0,0,0},{34,196,232},3);
		for (int i=0; i<6; ++i) for (int S : {-1,1}) Door.Paint(i%2 ? Dark : Yellow).Box(FVector(S*18,i*32-80,-70),{4,32,24},0);
		Make(this,BackDoor,Door);
	}
	Block({4530,0,180},{50,700,400});
	FRandomStream Rand(9387);
	for (int Side : {-1,1})
	{
		Solid(FVector(-1012.5,Side*315,160),{1575,60,350},Slate);
		Solid(FVector(2447.5,Side*315,160),{4205,60,350},Slate);
		for (int x=-1758; x<4140; x+=92)
		{
			if (x > -290 && x < 405) continue;
			const int32 Layer = GalleryLayer(x);
			const FLinearColor Base = Layer ? GalleryRock(Layer,false) : Slate;
			const double Band = 150 + 61*FMath::Sin(x*.008+Side);
			for (int z=0; z<360; z+=80)
				K.Paint((FMath::Abs(z-Band)<46 ? GalleryRock(Layer,true) : Base)*Rand.FRandRange(.6f,1.4f))
					.Rock(FVector(x,Side*(FMath::Abs(x+740)<250 ? 345 : 325),z+Rand.RandRange(-20,20)),{105,65,84},Rand.RandRange(1,9999));
			K.Paint(Base*.8f).Rock(FVector(x,Side*195,347),{120,160,82},x);
			K.Paint(WoodDark).Rock(FVector(x,Side*240,0),{60,50,24},x);
		}
		for (int x : {-1585,-1190,-900,-580,-258,378,880,1420,1960,2500,3040,3580,4120})
		{
			K.Paint(Wood).Box(FVector(x,Side*236,145),{25,25,290},4);
			K.Paint(Steel,.7f).Box(FVector(x,Side*236,65),{27,27,22});
			K.Paint(Warm,0,4).Cyl(FVector(x,Side*214,210),7,7,23);
			K.Paint(Dark).Box(FVector(x,Side*219,235),{26,32,5});
			if (Side == 1) K.Paint(Wood).Box(FVector(x,0,282),{28,500,24});
		}
		K.Paint(Steel,.7f).Box(FVector(1940,Side*80,1),{4520,6,3},1);
	}
	for (int Lane : {1,2})
	{
		const FTransform X = FMountainRun::LaneX(Lane);
		const FLinearColor Tone = Lane == 1 ? FLinearColor(.24f,.13f,.095f) : FLinearColor(.085f,.105f,.15f);
		auto Slab = [&](FVector P, FVector Size, FLinearColor C)
		{
			Block(X.TransformPosition(P),FVector(Size.Y,Size.X,Size.Z));
			K.At(X.GetLocation(),X.Rotator()).Paint(C).Box(P,Size,0);
		};
		Slab({1225,0,-25},{1750,690,50},WoodDark);
		Slab({1225,0,350},{1750,690,60},Tone);
		Slab({2130,0,160},{60,690,350},Tone);
		for (int Side : {-1,1})
		{
			Slab(FVector(1222,Side*315,160),{1755,60,350},Tone);
			for (int x=390; x<2090; x+=92)
			{
				for (int z=0; z<360; z+=80)
					K.Paint(Tone*Rand.FRandRange(.6f,1.5f)).Rock(FVector(x,Side*325,z+Rand.RandRange(-20,20)),{105,65,84},Rand.RandRange(1,9999));
				K.Paint(Tone*.8f).Rock(FVector(x,Side*195,347),{120,160,82},x+Lane);
			}
			for (int x : {318,860,1400,1940})
			{
				K.Paint(Wood).Box(FVector(x,Side*236,145),{25,25,290},4);
				K.Paint(Lane == 1 ? Rust*2 : Ice,.2f,Lane == 1 ? 0 : .6f).Box(FVector(x,Side*236,65),{27,27,22});
				K.Paint(Lane == 1 ? Warm : Ice,0,4).Cyl(FVector(x,Side*214,210),7,7,23);
				if (Side == 1) K.Paint(Wood).Box(FVector(x,0,282),{28,500,24});
			}
			K.Paint(Steel,.7f).Box(FVector(1160,Side*80,1),{1880,6,3},1);
		}
		for (int x=240; x<2090; x+=85) K.Paint(Wood).Box(FVector(x,0,0),{19,196,3},1);
		for (int x : {330,870,1410,1950}) Light(X.TransformPosition(FVector(x,65,214)),Lane == 1 ? Warm : Ice,36);
	}
	K.At();
	for (int x=-1640; x<4140; x+=480)
		Light(FVector(x,65,214),x < -250 ? Warm : (x/480)%2 ? Ice : Warm,36);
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
	const FLinearColor TeamColor = Team ? FLinearColor(1.f,.22f,.055f) : Ice;
	const FVector SellAt(-420,-235,0), FireAt(-420,235,0), ShopAt(-740,-240,0), BotsAt(-740,240,0), PlanAt(-1060,-235,0);
	Solid(SellAt+FVector(0,0,52),{205,90,104},Teal);
	K.Paint(Dark).Box(SellAt+FVector(0,0,108),{220,98,10});
	K.Paint(TeamColor,0,2.2f).Box(SellAt+FVector(0,0,115),{224,101,4});
	K.Paint(Steel,.7f).Cyl(SellAt+FVector(0,0,117),32,47,19);
	for (int i=0; i<5; ++i) K.Paint(Yellow,.6f).Box(SellAt+FVector(i*30-60,49,61),{14,6,55});

	// Furnace: brick body, glowing mouth and a chimney through the ceiling.
	Solid(FireAt+FVector(0,0,75),{190,110,150},Rust);
	for (int z=0; z<5; ++z)
		for (int i=0; i<5; ++i)
			if (i < 1 || i > 3 || z > 2) K.Paint(Rust*Rand.FRandRange(1.f,2.f)).Box(FireAt+FVector(i*38-76,-56,15+z*30),{35,8,26},2);
	K.Paint(Dark).Box(FireAt+FVector(0,-53,48),{108,8,90},3);
	K.Paint(FLinearColor(1.f,.27f,.03f),0,2.2f).Box(FireAt+FVector(0,-57,40),{86,6,62},6);
	for (int i=-2; i<=2; ++i) K.Paint(Dark,.6f).Box(FireAt+FVector(i*20,-62,40),{5,5,70},1);
	K.Paint(Steel*.6f,.5f).Cyl(FireAt+FVector(0,0,150),62,28,40).Cyl(FireAt+FVector(0,0,188),28,28,140);
	Fire = Light(FireAt+FVector(0,-110,70),FLinearColor(1.f,.33f,.07f),60);

	// Workshop bench with tools on the wall.
	Solid(ShopAt+FVector(0,0,46),{220,80,92},WoodDark);
	K.Paint(Wood).Box(ShopAt+FVector(0,0,96),{236,92,10},2);
	K.Paint(Wood*.7f).Box(ShopAt+FVector(0,-34,190),{230,8,130},2);
	for (int i=0; i<3; ++i)
	{
		K.At(ShopAt+FVector(i*70-70,-24,165),FRotator(0,0,0));
		PickModel(K,i == 0 ? 0 : i == 1 ? 1 : 5);
	}
	K.At().Paint(Red).Box(ShopAt+FVector(70,10,113),{52,28,24},3).Paint(Steel,.8f).Box(ShopAt+FVector(-60,8,108),{44,18,14},2).Cyl(ShopAt+FVector(-60,8,115),7,7,20);

	// Robot garage: a striped door frame and a control desk.
	K.Paint(Dark).Box(BotsAt+FVector(0,34,125),{230,14,230},2);
	for (int i=0; i<9; ++i) K.Paint(i%2 ? Dark : Yellow).Box(BotsAt+FVector(i*27-108,24,250),{27,16,22},0);
	for (int Edge : {-1,1}) K.Paint(Yellow).Box(BotsAt+FVector(Edge*118,24,125),{16,18,250},2);
	Solid(BotsAt+FVector(0,0,46),{150,60,92},Steel*.5f);
	K.Paint(Dark).Box(BotsAt+FVector(0,-8,100),{154,62,18},4);
	K.Paint(FLinearColor(.22f,1.f,.82f),0,1.6f).Box(BotsAt+FVector(-28,-34,102),{60,14,9},1);
	K.Paint(Red,0,1.3f).Ball(BotsAt+FVector(36,-30,112),{8,8,6},10).Paint(Yellow,0,1.3f).Ball(BotsAt+FVector(58,-30,112),{8,8,6},10);

	// Building table with a blueprint and a tiny model of the base.
	Solid(PlanAt+FVector(0,0,42),{210,90,84},Wood);
	K.Paint(FLinearColor(.03f,.14f,.42f),0,.5f).Box(PlanAt+FVector(0,0,87),{180,76,3},0);
	for (int i=0; i<5; ++i) K.Paint(Cream,0,.6f).Box(PlanAt+FVector(i*36-72,0,89),{2,70,1},0).Box(PlanAt+FVector(0,i*15-30,89),{170,2,1},0);
	K.Paint(Yellow).Box(PlanAt+FVector(-40,0,100),{26,26,22},2).Paint(Teal).Cyl(PlanAt+FVector(12,8,89),12,12,34).Paint(Red).Box(PlanAt+FVector(52,-8,97),{30,20,16},2);
	for (int B=0; B<NumBuilds; ++B) SiteBlocks.Add(Block(Site(B)+FVector(0,0,70),{150,120,140}));
	Light({-300,0,190},TeamColor,40);
	// Coloured posts tell the two bases apart.
	for (int side : {-1,1})
		for (int x : {-290,-1560})
			K.Paint(TeamColor,0,.82f).Box(FVector(x,side*217,220),{28,18,114},5);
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

	FKit Back, Empty, Gold, Stripes;
	Back.Paint(Slate*.58f).Box({24,0,0},{34,620,370});
	for (int i=0; i<8; ++i) Stripes.Paint(i%2 ? Dark : Yellow*.8f,0,i%2 ? 0 : .12f).Box(FVector(0,i*62-217,0),{8,62,15},0);
	Belts.SetNumZeroed(3);
	Treads.SetNumZeroed(3);
	for (int Lane=0; Lane<3; ++Lane)
	{
		UBoxComponent* Face = Block({420,0,160},{80,590,340});
		Face->SetRelativeRotation(FMountainRun::LaneX(Lane).Rotator());
		Faces.Add(Face);
		Make(this,Face,Back);
		for (int y=-280; y<=280; y+=40)
			for (int z=-160; z<=160; z+=40)
				Stones.Add(Make(this,Face,Empty,FVector(-24,y,z)));
		Warn.Add(Make(this,Face,Stripes,FVector(-60,0,-128)));
	}
	SiteLevel.Init(-1,NumBuilds);
	Sites.SetNumZeroed(NumBuilds);
	OreCluster(Gold);
	Vein = Make(this,Cave,Gold);
	BuildBots();
	if (GetNetMode()!=NM_DedicatedServer) BuildFleet();
	Refresh();
}

void Kop::ClodModel(FKit& K, int32 Kind, int32 Seed)
{
	if (Kind == 4)
	{
		K.Paint(FLinearColor(1.f,.48f,.02f),.7f,.63f).Rock({0,0,0},{20,17,15},Seed+13);
		K.Paint(FLinearColor(1.f,.79f,.14f),.5f,.92f).Rock({-7,4,10},{12,10,9},Seed+56);
		OreGlint(K,{-5,1,29},9);
	}
	else if (Kind == 1)
		K.Paint(Kop::Rust*1.6f,.3f,.2f).Rock(FVector::ZeroVector,{19,17,15},Seed+13).Paint(FLinearColor(.85f,.45f,.22f),.8f,.35f).Rock({-6,5,9},{11,9,8},Seed+41);
	else if (Kind == 2)
		K.Paint(FLinearColor(.03f,.033f,.045f),.6f,.05f).Rock(FVector::ZeroVector,{19,17,16},Seed+13).Rock({9,-7,7},{11,10,10},Seed+27);
	else if (Kind == 3)
		for (int J=0; J<4; ++J) K.Paint(FLinearColor(.25f,.62f,1.f),.1f,.8f).Cyl({0,0,-6},8,0,34,5,false,FVector(J%2 ? .5f : -.5f,J/2 ? .5f : -.5f,1).GetSafeNormal());
	else
	{
		K.Paint(Kop::Wood,0,.48f).Rock(FVector::ZeroVector,{19,17,15},Seed+13);
		K.Paint(FLinearColor(.34f,.76f,1.f),0,.8f).Cyl({0,0,24},0,4,6,5,false);
	}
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
	if (Faces.Num() < 3 || Run.Builds.Num() != Kop::NumBuilds) return;
	for (int B=0; B<Kop::NumBuilds; ++B) if (SiteLevel[B] != Run.Builds[B]) BuildSite(B);
	if (Fire) Fire->SetIntensity(Run.Job ? 85 : 14);
	if (Digger && Hauler)
	{
		const bool bDrill = Run.Drill > 0 && !Run.Outside();
		Digger->SetVisibility(bDrill);
		Auger->SetVisibility(bDrill);
		const FTransform Rig = FMountainRun::LaneX(Run.DrillLane);
		Digger->SetRelativeLocation(Rig.TransformPosition(FVector(Run.FaceAt(Run.DrillLane)-100,-155,0)));
		Digger->SetRelativeRotation(Rig.Rotator());
		bAugerRunning = bDrill && !Run.bDrillPaused && !Run.Blocked(Run.DrillLane) && Run.Dirt.Num() < Mountain::MaxLoose - 4
			&& Run.Bag(-1) < Mountain::GroundLimit - 4;
		if (!bAugerRunning) Auger->SetRelativeLocation(FVector(46,0,56));

		Hauler->SetVisibility(Run.Cart > 0);
		if (!Run.Cart) Hauler->SetRelativeLocation(Kop::CartHome);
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
		if (bVeinMoved) Vein->SetRelativeLocation(TargetPos);
	}
	int FrameCount = 0;
	for (int Lane=0; Lane<3; ++Lane)
	{
		const FTransform X = FMountainRun::LaneX(Lane);
		for (int i=0; i<Run.Braces[Lane]; ++i)
		{
			if (FrameCount >= Frames.Num())
			{
				FKit K;
				for (int S : {-1,1})
				{
					K.Paint(Kop::Steel*.8f,.75f).Box(FVector(0,S*232,150),{22,20,300},2);
					K.Paint(Kop::Yellow,.3f).Box(FVector(0,S*232,95),{25,23,16},1).Box(FVector(0,S*232,205),{25,23,16},1);
					K.Paint(Kop::Steel*.8f,.75f).Cyl(FVector(0,S*225,215),7,7,95,6,false,FVector(0,-S,1).GetSafeNormal());
				}
				K.Paint(Kop::Steel*.8f,.75f).Box({0,0,292},{24,520,22},2);
				Frames.Add(Kop::Make(this,Cave,K));
			}
			Frames[FrameCount]->SetRelativeLocation(X.TransformPosition(FVector(FMountainRun::FaceFor(Lane,FMountainRun::Gate(Lane,i))-45,0,0)));
			Frames[FrameCount]->SetRelativeRotation(X.Rotator());
			Frames[FrameCount++]->SetVisibility(true);
		}
		const double FaceX = Run.FaceAt(Lane);
		if (const int Parts = BeltLength(Lane); Parts != BeltParts[Lane]) BuildBelt(Lane,Parts);
		UBoxComponent* Face = Faces[Lane];
		const bool bOpen = !Lane && Run.Outside();
		// The key also changes with a new brace, which unveils richer rock.
		const int64 Key = Lane ? Run.SideDigs*4 + Run.Braces[Lane] : Run.Dug;
		if (RenderedDug[Lane] == Key && (Lane || !bVeinMoved))
		{
			Warn[Lane]->SetVisibility(!bOpen && Run.AtGate(Lane));
			continue;
		}
		RenderedDug[Lane] = Key;
		const int32 Layer = Lane ? Run.Braces[Lane] : GalleryLayer(FaceX);
		Face->SetRelativeLocation(X.TransformPosition(FVector(FaceX+40,0,160)));
		Face->SetVisibility(!bOpen,true);
		Warn[Lane]->SetVisibility(!bOpen && Run.AtGate(Lane));
		Face->SetCollisionEnabled(bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
		const int PerFace = Stones.Num()/3;
		for (int Ix=Lane*PerFace; Ix<(Lane+1)*PerFace; ++Ix)
		{
			auto* S = Stones[Ix];
			FVector P = S->GetRelativeLocation();
			if (Layer != RenderedLayer[Lane])
			{
				// Stable facets as we dig. Only the mineral bands change between strata.
				const int32 Seed = 1 + int32(P.Y+280)*10 + int32(P.Z+160)/40;
				const double Band = FMath::Sin(.035*P.Z+.011*P.Y+Layer);
				const float Shade = .68f + .66f*Kop::Hash(Seed,Layer,0,316);
				FKit Tile;
				if (!Lane) Tile.Paint(GalleryRock(Layer,Band>.64)*Shade).Rock(FVector::ZeroVector,{31,38,38},Seed);
				else
				{
					// Ore shows as metal lumps, coal as black glass, crystals only behind the first brace.
					const float Pick = Kop::Hash(Seed,Layer,Lane,77);
					Tile.Paint((Lane == 1 ? FLinearColor(.27f,.13f,.085f) : FLinearColor(.075f,.085f,.11f))*Shade).Rock(FVector::ZeroVector,{31,38,38},Seed);
					if (Lane == 2 && Layer && Pick < .1f + .05f*Layer)
						for (int J=0; J<3; ++J) Tile.Paint(FLinearColor(.25f,.62f,1.f),.1f,.8f).Cyl({-14,0,0},7,0,34,5,false,FVector(-1,J-1,.5f*J-.4f).GetSafeNormal());
					else if (Pick > .72f - .06f*Layer)
						Tile.Paint(Lane == 1 ? FLinearColor(.75f,.36f,.16f) : FLinearColor(.02f,.022f,.03f),.8f,Lane == 1 ? .15f : 0).Rock({-19,0,0},{20,19,17},Seed+3);
				}
				S->CreateMeshSection(0,Tile.V,Tile.T,Tile.N,Tile.UV,Tile.UV1,Tile.None,Tile.None,
					Tile.C,TArray<FProcMeshTangent>(),false);
			}
			P.X = -24;
			const double Stratum = (FaceX-380.)/320.;
			const double Ripple = FMath::Sin(Stratum + P.Y*.04 + P.Z*.02);
			P.X += 5*Ripple;
			if (!Lane && Run.HasVein())
			{
				const double D = FVector2D(P.Y-TargetPos.Y,P.Z+160-TargetPos.Z).Size();
				P.X += FMath::Clamp(46.-D*.65,0.,26.);
			}
			for (const FVector& Cut : Run.Cuts)
			{
				if (int(Cut.X)/1000 != Lane) continue;
				const double D = FVector2D(P.Y-Cut.Y,P.Z+160-Cut.Z).Size();
				P.X += FMath::Max(0., Cut.X - 1000*Lane - D*.48);
			}
			P.X = FMath::Min(P.X, 19.);
			S->SetRelativeLocation(P);
		}
		RenderedLayer[Lane] = Layer;
	}
	while (FrameCount < Frames.Num()) Frames[FrameCount++]->SetVisibility(false);
	int NormalCount = 0, GoldCount = 0, OreCount = 0, CoalCount = 0, GemCount = 0;
	for (const FMountainClod& D : Run.Dirt)
	{
		if (D.Carrier >= 0) continue;
		auto& Pool = D.bGold ? Nuggets : D.Kind == 1 ? Ores : D.Kind == 2 ? Coals : D.Kind == 3 ? Gems : Pieces;
		int& Index = D.bGold ? GoldCount : D.Kind == 1 ? OreCount : D.Kind == 2 ? CoalCount : D.Kind == 3 ? GemCount : NormalCount;
		if (Index >= Pool.Num())
		{
			FKit K;
			Kop::ClodModel(K,D.bGold ? 4 : D.Kind,Index);
			Pool.Add(Kop::Make(this,Cave,K));
		}
		Pool[Index]->SetRelativeLocation(D.Pos);
		Pool[Index++]->SetVisibility(true);
	}
	while (NormalCount < Pieces.Num()) Pieces[NormalCount++]->SetVisibility(false);
	while (OreCount < Ores.Num()) Ores[OreCount++]->SetVisibility(false);
	while (CoalCount < Coals.Num()) Coals[CoalCount++]->SetVisibility(false);
	while (GemCount < Gems.Num()) Gems[GemCount++]->SetVisibility(false);
	while (GoldCount < Nuggets.Num()) Nuggets[GoldCount++]->SetVisibility(false);
}
