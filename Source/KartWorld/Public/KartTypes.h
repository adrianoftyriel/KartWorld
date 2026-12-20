// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "KartTypes.generated.h"

class AKartPawn;
class AKartItemActorBase;

// =====================================================================================
//  Roster / content identifiers.  Keep in sync with Content/KartWorld/Data DataTables
//  (@gemini-neon) - enum entry names are the DataTable row names.
// =====================================================================================

UENUM(BlueprintType)
enum class EKartTrackId : uint8
{
	None						UMETA(DisplayName = "None"),
	Canada_RockyMountainMine	UMETA(DisplayName = "Canada - Rocky Mountain Mine & Maple Run"),
	Scotland_HighlandLoch		UMETA(DisplayName = "Scotland - Highland Loch & Castle Circuit"),
	Brazil_CarnivalCoast		UMETA(DisplayName = "Brazil - Carnival Coast & Jungle Canopy")
};

UENUM(BlueprintType)
enum class EKartRacerId : uint8
{
	None,
	Mountie,
	Lumberjack,
	Beaver,
	HighlandShepherd,
	Bagpiper,
	ThistleKnight,
	CarnivalDancer,
	BeachFootballer,
	JungleExplorer
};

UENUM(BlueprintType)
enum class EKartVehicleId : uint8
{
	None,
	MiningCart,
	BeaverLogFlume,
	BagpipeRocketKart,
	ArgyleBuggy,
	SoccerBallTurboKart,
	CocoBuggyV8
};

UENUM(BlueprintType)
enum class EKartMountId : uint8
{
	None,
	Moose,
	GrizzlyBear,
	BlackfaceSheep,
	Toucan,
	Capybara
};

/** The nine power-ups. */
UENUM(BlueprintType)
enum class EKartItemType : uint8
{
	None				UMETA(DisplayName = "None"),
	HaggisBomb			UMETA(DisplayName = "Haggis Bomb"),
	BagpipeSonicBlast	UMETA(DisplayName = "Bagpipe Sonic Blast"),
	SyrupSlick			UMETA(DisplayName = "Poutine / Maple Syrup Slick"),
	SambaRocket			UMETA(DisplayName = "Carnival Samba Rocket"),
	CurlingStone		UMETA(DisplayName = "Curling Stone"),
	TartanShield		UMETA(DisplayName = "Tartan Argyle Shield"),
	BeaverDam			UMETA(DisplayName = "Beaver Dam Barricade"),
	EspressoTripleBoost	UMETA(DisplayName = "Espresso / Yerba Mate Triple Boost"),
	MooseAntlerRam		UMETA(DisplayName = "Moose Antler Ram")
};

/** Highest valid EKartItemType value (for random roulette rolls). */
static constexpr int32 KartNumItemTypes = 9;

UENUM(BlueprintType)
enum class EKartRaceState : uint8
{
	Lobby,
	Intro,
	Countdown,
	Racing,
	Finished,
	Podium
};

UENUM(BlueprintType)
enum class EKartSplitScreenMode : uint8
{
	Single					UMETA(DisplayName = "1P Full Screen"),
	TwoPlayerHorizontal		UMETA(DisplayName = "2P Horizontal (top/bottom)"),
	ThreePlayerFavorTop		UMETA(DisplayName = "3P Favor Top"),
	FourPlayerGrid			UMETA(DisplayName = "4P Grid 2x2")
};

UENUM(BlueprintType)
enum class EKartMovementState : uint8
{
	Grounded,
	Airborne,
	Hopping,		// short vertical hop used to start a drift
	Drifting,
	Spinout,		// hit by item: uncontrolled spin
	Dizzy,			// steering scrambled (haggis cloud)
	Respawning,		// being placed back on the track (Lakitu-style fade)
	Disabled		// countdown / race finished etc.
};

UENUM(BlueprintType)
enum class EKartDriftTier : uint8
{
	None,
	Tier1	UMETA(DisplayName = "Tier 1 (blue sparks)"),
	Tier2	UMETA(DisplayName = "Tier 2 (orange sparks)"),
	Tier3	UMETA(DisplayName = "Tier 3 (purple sparks)")
};

UENUM(BlueprintType)
enum class EKartBoostSource : uint8
{
	DriftTier1,
	DriftTier2,
	DriftTier3,
	BoostPanel,
	StartBoost,
	Espresso,
	MooseRam,
	Other
};

/** Surface classes. Mapped from UPhysicalMaterial::SurfaceType (SurfaceType1..5 in DefaultEngine.ini). */
UENUM(BlueprintType)
enum class EKartSurface : uint8
{
	Road		UMETA(DisplayName = "Road (SurfaceType1)"),
	OffRoad		UMETA(DisplayName = "Off-road (SurfaceType2)"),
	BoostPanel	UMETA(DisplayName = "Boost panel (SurfaceType3)"),
	Ice			UMETA(DisplayName = "Ice (SurfaceType4)"),
	Syrup		UMETA(DisplayName = "Syrup (SurfaceType5)")
};

UENUM(BlueprintType)
enum class EKartHitType : uint8
{
	Spinout,		// full spin, lose control
	Dizzy,			// steering scrambled
	Slow,			// speed multiplier for a while (syrup)
	Knockback,		// impulse only (barricade bump, ram)
	Explosion		// spinout + knockback from the blast centre
};

UENUM(BlueprintType)
enum class EKartHitResult : uint8
{
	Applied,
	BlockedByShield,
	BlockedByInvulnerability,
	Ignored
};

UENUM(BlueprintType)
enum class EKartControllerType : uint8
{
	Human,
	AI
};

UENUM(BlueprintType)
enum class EKartAIDifficulty : uint8
{
	Easy,
	Normal,
	Hard,
	Insane
};

// =====================================================================================
//  Canonical socket / bone names (match @gemini-neon Tools/BlenderGen contract)
//  UE strips the "SOCKET_" prefix when importing FBX empties as static mesh sockets, so
//  AKartPawn::FindKartSocket() accepts either spelling.
// =====================================================================================
namespace KartSockets
{
	static const FName WheelFL(TEXT("SOCKET_Wheel_FL"));
	static const FName WheelFR(TEXT("SOCKET_Wheel_FR"));
	static const FName WheelRL(TEXT("SOCKET_Wheel_RL"));
	static const FName WheelRR(TEXT("SOCKET_Wheel_RR"));
	static const FName RiderSeat(TEXT("SOCKET_RiderSeat"));
	static const FName Saddle(TEXT("SOCKET_Saddle"));
	static const FName Head(TEXT("SOCKET_Head"));
	static const FName ExhaustL(TEXT("SOCKET_Exhaust_L"));
	static const FName ExhaustR(TEXT("SOCKET_Exhaust_R"));
	static const FName ItemMount(TEXT("SOCKET_ItemMount"));
	static const FName ItemOrigin(TEXT("SOCKET_ItemOrigin"));
	static const FName VFXCore(TEXT("SOCKET_VFX_Core"));
}

// =====================================================================================
//  Structs
// =====================================================================================

/** Selected combination for one racer. */
USTRUCT(BlueprintType)
struct KARTWORLD_API FKartRacerLoadout
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart")
	EKartRacerId Racer = EKartRacerId::Mountie;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart")
	EKartVehicleId Vehicle = EKartVehicleId::MiningCart;

	/** None = rider sits directly in the vehicle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart")
	EKartMountId Mount = EKartMountId::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kart")
	int32 ColorVariant = 0;
};

/** Everything arcade-physics related that designers may tune per vehicle (all units cm, cm/s, deg). */
USTRUCT(BlueprintType)
struct KARTWORLD_API FKartMovementTuning
{
	GENERATED_BODY()

	// --- Speed ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed", meta = (ClampMin = "100"))
	float MaxSpeed = 2400.f;				// ~86 km/h "150cc"-like, cm/s
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed")
	float MaxReverseSpeed = 700.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed")
	float Acceleration = 1500.f;			// cm/s^2 at 0 speed
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed")
	float BrakeDeceleration = 3200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed")
	float CoastDeceleration = 600.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed")
	float ReverseAcceleration = 900.f;

	// --- Steering ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float TurnRateLow = 120.f;				// deg/s at low speed
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float TurnRateHigh = 70.f;				// deg/s at max speed
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float SteerResponse = 9.f;				// input smoothing (1/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float Grip = 10.f;						// lateral velocity decay (1/s) when not drifting
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering")
	float IceGripMultiplier = 0.25f;

	// --- Hop / drift ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float HopVelocity = 380.f;				// cm/s upward impulse on hop
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float MinDriftSpeed = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float DriftGrip = 2.2f;					// lower grip => visible slide
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float DriftBaseTurnRate = 95.f;			// deg/s toward drift direction
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float DriftSteerRange = 55.f;			// +/- deg/s steering authority while drifting
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float DriftChargeRate = 1.0f;			// charge units/s (scaled by steer amount)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float Tier1Charge = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float Tier2Charge = 2.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float Tier3Charge = 3.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float Tier1BoostTime = 0.7f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float Tier2BoostTime = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	float Tier3BoostTime = 1.9f;

	// --- Boost ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boost")
	float BoostSpeedMultiplier = 1.35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boost")
	float BoostAccelerationMultiplier = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boost")
	float BoostPanelDuration = 1.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boost")
	float StartBoostDuration = 1.0f;
	/** Throttle must be pressed within this window (s) before "GO" to get a start boost. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boost")
	float StartBoostWindow = 0.6f;

	// --- Terrain ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	float OffRoadSpeedMultiplier = 0.55f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	float OffRoadDrag = 1400.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	float RideHeight = 40.f;				// cm from chassis origin to ground
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	float GroundTraceExtra = 60.f;			// trace length beyond RideHeight
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	float Gravity = 2400.f;					// cm/s^2 (arcade, heavier than 980)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	float AlignSpeed = 12.f;				// up-vector smoothing (1/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	float WheelHalfTrack = 55.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	float WheelHalfBase = 80.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	float MaxGroundAngleDeg = 55.f;			// steeper = wall

	// --- Hits ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hits")
	float SpinoutDuration = 1.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hits")
	float SpinoutRevolutions = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hits")
	float PostHitInvulnerability = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hits")
	float DizzyDuration = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hits")
	float WallBounce = 0.35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hits")
	float WallScrapeSpeedLoss = 0.35f;		// fraction of speed lost on a glancing wall hit at 90 deg
};

/** Per-racer race bookkeeping, owned/updated by ASplineTrackManager and read by HUD/AI/items. */
USTRUCT(BlueprintType)
struct KARTWORLD_API FKartRacerState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	TWeakObjectPtr<AKartPawn> Pawn;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 RacerIndex = INDEX_NONE;			// 0..7 spawn/grid slot

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 LocalPlayerIndex = INDEX_NONE;	// 0..3 for humans, INDEX_NONE for AI

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	bool bIsHuman = false;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 CurrentLap = 1;					// 1-based, clamps to TotalLaps while racing

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 NextCheckpoint = 0;

	/** Total race progress in cm: (CompletedLaps * TrackLength) + distance along spline. Monotonic sort key. */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float RaceDistance = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float DistanceAlongSpline = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 Place = 0;						// 1..8

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	bool bFinished = false;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float FinishTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float CurrentLapTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float BestLapTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	TArray<float> LapTimes;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	bool bWrongWay = false;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	FTransform LastCheckpointTransform;
};

/** Poll-able snapshot for the HUD (one per local player). */
USTRUCT(BlueprintType)
struct KARTWORLD_API FKartHUDData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float SpeedKph = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float Speed01 = 0.f;					// 0..1 of unboosted max speed (can exceed 1 when boosting)
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 Lap = 1;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 TotalLaps = 3;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 Place = 1;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 NumRacers = 8;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	EKartDriftTier DriftTier = EKartDriftTier::None;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float DriftCharge01 = 0.f;				// 0..1 towards Tier3
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bBoosting = false;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float Boost01 = 0.f;					// remaining boost time / max boost time
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	EKartItemType HeldItem = EKartItemType::None;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 HeldItemCharges = 0;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bItemRouletteSpinning = false;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	EKartItemType RouletteDisplayItem = EKartItemType::None;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bWrongWay = false;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float RaceTime = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float LapTime = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float BestLapTime = 0.f;
	/** 0..1 normalised position on the track bounds (X right, Y down) for the minimap. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	FVector2D MinimapPosition = FVector2D::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float MinimapHeadingDeg = 0.f;
};

/** One minimap blip. */
USTRUCT(BlueprintType)
struct KARTWORLD_API FKartMinimapBlip
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	FVector2D Position = FVector2D::ZeroVector;		// normalised 0..1
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 Place = 0;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 RacerIndex = INDEX_NONE;
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 LocalPlayerIndex = INDEX_NONE;			// INDEX_NONE for AI
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bIsHuman = false;
};

/** Describes one hit applied to a kart (item, hazard, collision). */
USTRUCT(BlueprintType)
struct KARTWORLD_API FKartHitInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	EKartHitType Type = EKartHitType::Spinout;

	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	TWeakObjectPtr<AActor> Instigator;

	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	EKartItemType SourceItem = EKartItemType::None;

	/** Seconds (Dizzy / Slow). 0 = use the kart's tuning default. */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	float Duration = 0.f;

	/** Slow multiplier for Type==Slow (0..1). */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	float Magnitude = 0.5f;

	/** World-space impulse for Knockback / Explosion (cm/s). */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	FVector Impulse = FVector::ZeroVector;

	/** Hit ignores the Tartan Shield (e.g. hits from the kart's own item). */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	bool bBypassShield = false;

	/** Set true for hits that only trip the shield but cannot spin out (e.g. light bumps). */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	bool bIgnoreInvulnerability = false;
};

// =====================================================================================
//  Shared delegates
// =====================================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKartDriftTierChanged, EKartDriftTier, NewTier);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKartBoostStarted, EKartBoostSource, Source, float, Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FKartSimpleEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKartFloatEvent, float, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKartBoolEvent, bool, bValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKartSurfaceChanged, EKartSurface, NewSurface);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKartHitReceived, const FKartHitInfo&, HitInfo, EKartHitResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKartItemChanged, EKartItemType, Item, int32, Charges);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKartItemUsed, EKartItemType, Item);
