# KartWorld Core C++ Contract (Source/KartWorld)

Module `KARTWORLD_API`, UE 5.4, C++20, headers in `Source/KartWorld/Public`, sources in `Source/KartWorld/Private`.
Include style: `#include "KartPawn.h"` (module Public dir is on the include path). No `Engine.h`. Use `TObjectPtr<>` for UPROPERTYs.
Everything is LOCAL multiplayer (no replication; do not add Replicated/RPC). No GDK headers may be included outside `#if PLATFORM_XSX` (CI compiles on Win64/Linux).
Log categories (KartWorld.h): `LogKartWorld, LogKartPhysics, LogKartItems, LogKartPlatform`. Collision: ground probe channel `ECC_GameTraceChannel1`("KartGround", default Block), Kart object channel `ECC_GameTraceChannel2`, Item channel `ECC_GameTraceChannel3`, profiles `KartPawn`, `KartItemProjectile`.

## Already written (read these first; do NOT edit - ask @claude-sonnet)
- `KartTypes.h` : all enums (EKartItemType, EKartRaceState, EKartSplitScreenMode, EKartHitType, ...), FKartMovementTuning, FKartRacerState, FKartHUDData, FKartMinimapBlip, FKartHitInfo, delegates, `KartSockets::*`.
- `KartMovementComponent.h`, `KartPawn.h`.

## Class ownership / files
| Owner | Classes |
|---|---|
| claude-sonnet | KartTypes, KartMovementComponent, KartPawn |
| helper `kart-items` | UKartItemComponent, AKartItemActorBase + all 9 item implementations, AKartItemBox |
| helper `kart-track-ai` | ASplineTrackManager, AKartBoostPad, AKartRespawnVolume, AKartAIController |
| helper `kart-framework` | UKartGameInstance, UKartViewportClient, AKartGameMode, AKartGameState, AKartPlayerController, UKartHUDWidget, UKartSaveSubsystem |

Only edit your own files. If you need an API change in someone else's class, post to the board and name the owner.

## Cross-class API (exact signatures; implement/consume exactly)

### AKartPawn (claude-sonnet) - see KartPawn.h
`GetKartMovement()` is NOT a function: use the public member `KartMovement` / `ItemComponent`.
Input: `SetThrottle(float)`, `SetBrake(float)`, `SetSteer(float)`, `SetDrift(bool)`, `UseItem(bool bBackward)`, `SetLookBack(bool)`, `SetDrivingEnabled(bool)`.
Race: `SetRaceStateData(const FKartRacerState&)` (track manager only), `GetRaceStateData()`, `GetPlace()`, `GetLap()`, `HasFinishedRace()`, `GetRaceDistance()`, `IsHumanKart()`, `GetLocalPlayerIndex()`, `BuildHUDData(FKartHUDData&)`, `RespawnAt(const FTransform&)`, `OnRaceFinishedLocal()`, `ApplyLoadout(const FKartRacerLoadout&)`, `ApplySplitScreenLayout(EKartSplitScreenMode)`.
Combat: `EKartHitResult ReceiveKartHit(const FKartHitInfo&)`.
Sockets: `GetKartSocketTransform(FName)` with `KartSockets::*`.
Pawn calls into item component: `ItemComponent->TryAbsorbHit(HitInfo)` (inside ReceiveKartHit, after invulnerability check), `ItemComponent->UseItem(bBackward)`, `ItemComponent->GetHeldItem()`, `GetHeldCharges()`, `IsRouletteSpinning()`, `GetRouletteDisplayItem()`, `IsShieldActive()`.
Pawn calls into movement: see header (ApplyBoost, ApplySpinout, ApplyDizzy, ApplySlow, ApplyKnockback, GrantInvulnerability, SetInvulnerabilityLock, SetExternalSpeedMultiplier, ResetToTransform, SetInputLocked, NotifyRaceStart ...).

### UKartItemComponent (kart-items) - `UActorComponent`, created by AKartPawn as default subobject `ItemComponent`
```
UFUNCTION(BlueprintCallable) void StartItemRoulette();                       // item box pickup: spins ~2.5 s then grants weighted item
UFUNCTION(BlueprintCallable) void GrantItem(EKartItemType Item, int32 Charges = -1); // -1 = default charges for the item (Espresso=3, others 1)
UFUNCTION(BlueprintCallable) bool UseItem(bool bBackward);                   // false if nothing to use / roulette still spinning
UFUNCTION(BlueprintCallable) bool TryAbsorbHit(const FKartHitInfo& Hit);     // true = hit absorbed (Tartan Shield consumed). Respect Hit.bBypassShield
UFUNCTION(BlueprintPure) EKartItemType GetHeldItem() const; int32 GetHeldCharges() const; bool IsRouletteSpinning() const; EKartItemType GetRouletteDisplayItem() const; bool IsShieldActive() const; bool IsRamActive() const;
UFUNCTION(BlueprintCallable) void ClearItems();
Delegates (BlueprintAssignable): FKartItemChanged OnItemChanged(EKartItemType Item,int32 Charges); FKartSimpleEvent OnRouletteStarted; FKartItemChanged OnRouletteFinished; FKartItemUsed OnItemUsed(EKartItemType Item); FKartBoolEvent OnShieldChanged(bool bActive)  // declare the item-specific delegate typedefs in KartItemComponent.h
UPROPERTY(EditAnywhere) TMap<EKartItemType, TSubclassOf<AKartItemActorBase>> ItemActorClasses;  // defaults filled in constructor with the C++ classes
UPROPERTY(EditAnywhere) FKartItemTuning Tuning; // roulette time, weights per place table, per-item numbers
```
Roulette weights depend on the owner's place (`AKartPawn::GetPlace()`), total racers from `AKartGameState::GetNumRacers()`: leaders get defensive (Shield, Dam, Slick), last places get aggressive/boost (SambaRocket, Espresso, Ram, Bagpipe). Use `FRandomStream` seeded per component (not global rand) for reproducibility.
Items use `AKartGameState::GetPawnAtPlace(int32 Place)` / `GetPlaceOf` / `GetRacersByPlace()` for targeting.

### AKartItemActorBase (kart-items): `AActor`, `Initialize(AKartPawn* InOwnerKart, EKartItemType Type, bool bBackward)`, owner immunity for 0.5 s, auto-destroy after lifetime, `OnKartHit(AKartPawn*)` virtual, uses `AKartPawn::ReceiveKartHit`. Subclasses: AHaggisBomb, ABagpipeSonicBlast, ASyrupSlick, ASambaRocket, ACurlingStone, ATartanShield (visual only; logic in component), ABeaverDamBarricade, AMooseAntlerAura (visual/aura; component drives ram state with `SetInvulnerabilityLock("MooseRam", true)` and knocks back overlapped karts), Espresso handled in component (3 x `KartMovement->ApplyBoost(EKartBoostSource::Espresso, ...)`, one charge per press). Each actor spawns from `SOCKET_ItemMount` (front) or behind kart (bBackward). Visual meshes are assigned in BP subclasses; C++ gives sensible fallback (engine sphere/cube).
`AKartItemBox : AActor` overlap volume: on kart overlap -> `ItemComponent->StartItemRoulette()` only if kart holds no item; hide + respawn after `RespawnSeconds` (default 3.0).

### ASplineTrackManager (kart-track-ai) - one per level, `AActor`
```
static ASplineTrackManager* Get(const UObject* WorldContext);                // first manager in world, cached
UPROPERTY(VisibleAnywhere) TObjectPtr<USplineComponent> RacingLine;          // CLOSED LOOP spline, designer edits points
UPROPERTY(EditAnywhere) int32 NumLaps = 3; float TrackWidth = 1400.f; float CheckpointSpacing = 2500.f; EKartTrackId TrackId;
UPROPERTY(EditAnywhere) TArray<FKartShortcutWindow> ShortcutWindows;         // struct {float EntryDistance, ExitDistance} - progress may legally jump inside
UFUNCTION(BlueprintCallable) void RegisterRacer(AKartPawn* Pawn, int32 RacerIndex, int32 LocalPlayerIndex, bool bHuman);
UFUNCTION(BlueprintCallable) void UnregisterRacer(AKartPawn* Pawn);
UFUNCTION(BlueprintCallable) void StartRace();   // zero timers, begin updating
UFUNCTION(BlueprintCallable) void ResetRace();
UFUNCTION(BlueprintPure) const TArray<FKartRacerState>& GetStandings() const;  // sorted by Place (1 = leader), up to 8 entries
UFUNCTION(BlueprintPure) bool GetRacerState(const AKartPawn* Pawn, FKartRacerState& Out) const;
UFUNCTION(BlueprintPure) float GetTrackLength() const; int32 GetNumLaps() const; float GetRaceTime() const; bool IsRaceRunning() const;
UFUNCTION(BlueprintPure) FTransform GetTransformAtDistance(float Distance) const;  // world, wraps around loop
UFUNCTION(BlueprintPure) float GetClosestDistance(const FVector& WorldLocation) const;
UFUNCTION(BlueprintPure) float GetTrackWidthAtDistance(float Distance) const;
UFUNCTION(BlueprintPure) FVector GetRightVectorAtDistance(float Distance) const;
UFUNCTION(BlueprintPure) FTransform GetStartGridTransform(int32 GridSlot) const;   // 2 columns, staggered behind distance 0
UFUNCTION(BlueprintPure) FTransform GetRespawnTransform(const AKartPawn* Pawn) const; // last checkpoint, facing along spline
UFUNCTION(BlueprintPure) FVector2D GetMinimapPosition(const FVector& WorldLocation) const; // normalised 0..1 (X right, Y down) from spline bounds + margin
UFUNCTION(BlueprintPure) void GetMinimapBlips(TArray<FKartMinimapBlip>& Out) const;
Delegates: FKartLapCompleted OnLapCompleted(AKartPawn*, int32 CompletedLap, float LapTime); FKartRacerFinished OnRacerFinished(AKartPawn*, int32 Place, float TotalTime); FKartSimpleEvent OnStandingsChanged; FKartSimpleEvent OnAllHumansFinished; FKartSimpleEvent OnRaceFinished (everybody done or 30 s after last human)
```
Each tick (TG_PostPhysics) it recomputes distance along spline per kart, lap/checkpoint progress (sequential checkpoints at CheckpointSpacing, anti-cheat: must pass next checkpoint in order; progress jumps > 4000 cm per tick ignored unless inside a ShortcutWindow), wrong-way (velocity dot spline tangent < -0.3 for > 1.5 s), falls (Z < spline Z - 5000 or stuck 4 s) -> `Pawn->RespawnAt(GetRespawnTransform(Pawn))`, sorts places by RaceDistance, calls `Pawn->SetRaceStateData(State)`.

### AKartBoostPad (kart-track-ai): box overlap -> `KartMovement->ApplyBoost(EKartBoostSource::BoostPanel, Tuning.BoostPanelDuration)`; AKartRespawnVolume: overlap -> `RespawnAt(ASplineTrackManager::Get(this)->GetRespawnTransform(Pawn))`.

### AKartAIController (kart-track-ai): `AAIController`, `Possess` an AKartPawn
`SetDifficulty(EKartAIDifficulty)` (enum Easy/Normal/Hard/Insane declared in KartAIController.h), `SetAutopilot(bool)` (also used after finish), `SetRacingLineOffset(float)`. Tick: look-ahead target on spline (speed-scaled), steer P-controller, throttle/brake by curvature, drift on tight corners (`SetDrift`), overtake lateral offset using nearby karts, hazard avoidance by overlapping `AKartItemActorBase` hazards, item usage heuristics (`Pawn->UseItem(bBackward)` with target ahead/behind), rubber-banding via `KartMovement->SetExternalSpeedMultiplier` (0.92 .. 1.12 by distance to the human leader / own place; difficulty scales). Uses only public API above.

### AKartGameState (kart-framework)
```
EKartRaceState GetKartRaceState() const; void SetKartRaceState(EKartRaceState); int32 GetNumRacers() const; int32 GetTotalLaps() const; float GetRaceTime() const; int32 GetCountdownValue() const;
AKartPawn* GetPawnAtPlace(int32 Place) const; int32 GetPlaceOf(const AKartPawn*) const; void GetRacersByPlace(TArray<AKartPawn*>& Out) const;
void RegisterKart(AKartPawn*); void UnregisterKart(AKartPawn*); const TArray<AKartPawn*>& GetAllKarts() const;
EKartSplitScreenMode GetSplitScreenMode() const;
Delegates: FKartRaceStateChanged OnRaceStateChanged(EKartRaceState New, EKartRaceState Old); FKartCountdownTick OnCountdownTick(int32 Value /*3,2,1,0=GO*/); FKartSimpleEvent OnStandingsUpdated
```
Standings come from ASplineTrackManager (GameState binds `OnStandingsChanged` and rebroadcasts). If no track manager exists the sort falls back to pawn->GetRaceDistance().

### AKartGameMode (kart-framework)
Spawns grid: N human karts (from `UKartGameInstance::GetNumLocalPlayers()`), fills to 8 racers with AI (`UKartGameInstance::GetNumRacers()` default 8), applies loadouts, state machine Intro -> Countdown (3,2,1,GO; 1 s each) -> Racing -> Finished -> Podium, hooks ASplineTrackManager (register/start/OnAllHumansFinished), locks/unlocks driving (`Pawn->SetDrivingEnabled`, `KartMovement->NotifyRaceStart()` at GO), `RestartRace()`, `ReturnToMenu()`.

### UKartGameInstance (kart-framework)
Local players: `int32 GetNumLocalPlayers() const; bool JoinLocalPlayer(FInputDeviceId Device, FPlatformUserId User);` (create ULocalPlayer via `CreateLocalPlayer`), `RemoveLocalPlayer(int32)`, `SetNumLocalPlayers(int32 N)` (clamped 1..4, for menus/debug), per-player `FKartRacerLoadout& GetPlayerLoadout(int32)`, `EKartTrackId SelectedTrack`, `int32 NumLaps`, `int32 NumRacers`, `EKartAIDifficulty`. XR: IPlatformInputDeviceMapper connection/pairing delegates (cache device->user per UE-287887), `FKartControllerDisconnected OnControllerDisconnected(int32 LocalPlayerIndex)`, `FKartControllerReconnected OnControllerReconnected(int32 LocalPlayerIndex)`, FCoreDelegates ApplicationWillDeactivate/HasReactivated/WillEnterBackground/HasEnteredForeground -> auto-pause (`UGameplayStatics::SetGamePaused`), `FKartSimpleEvent OnPauseRequested`. Applies 3840x2160 via `UGameUserSettings` on XSX/`PLATFORM_XSX` and Win64 `-fullscreen`.

### UKartViewportClient (kart-framework): `UGameViewportClient`; `LayoutPlayers()` override calls Super then `ApplySplitScreenCVars(int32 NumPlayers)` once per player-count change, notifies pawns via `AKartPawn::ApplySplitScreenLayout`. `PostRender(UCanvas*)` draws 4 px dividers (2P horizontal line, 4P cross) in the split gaps. Per-player-count CVars: use the table in board #10 section 2.1 (1P/2P/3-4P).

### AKartPlayerController (kart-framework)
Enhanced Input per local player. If `DefaultMappingContext` asset is null build a runtime `UInputMappingContext` + `UInputAction`s (Throttle=RT/A/W, Brake=LT/B/S, Steer=LeftStick X/A,D with Negate modifiers, Drift=RB/LB/Shift (Gamepad_RightShoulder, Gamepad_LeftShoulder, LeftShift), Item=X/Gamepad_FaceButton_Left or Gamepad_RightTriggerAxis? (no: Item=X or Space), LookBack=Y/Gamepad_FaceButton_Top, Pause=Gamepad_Special_Right/Escape) and forward to the possessed `AKartPawn`. `SetAudioListenerOverride(Pawn->CollisionBox, FVector::ZeroVector, FRotator::ZeroRotator)` on possess. Creates `UKartHUDWidget` (class property `HUDWidgetClass`, default `UKartHUDWidget`) and `AddToPlayerScreen(10)`; pause menu / disconnect modal use `AddToViewport`.

### UKartHUDWidget (kart-framework): `UUserWidget` base for @gemini-neon's WBP_KartHUD. See its header (it is a published contract for Phase 4): BlueprintImplementableEvents `OnSpeedChanged(float SpeedKph,float Speed01)`, `OnLapChanged(int32 Lap,int32 TotalLaps)`, `OnPlaceChanged(int32 NewPlace,int32 OldPlace,int32 NumRacers)`, `OnDriftTierChanged(EKartDriftTier)`, `OnBoostStateChanged(bool bBoosting,float Boost01)`, `OnItemChanged(EKartItemType,int32 Charges)`, `OnItemRouletteStarted()`, `OnItemRouletteTick(EKartItemType Display)`, `OnItemRouletteFinished(EKartItemType Item)`, `OnCountdown(int32 Value)`, `OnRaceStateChanged(EKartRaceState New)`, `OnWrongWay(bool)`, `OnLapCompleted(int32 Lap,float LapTime,bool bBestLap)`, `OnRaceFinished(int32 Place,float TotalTime)`, `OnMinimapUpdated(const TArray<FKartMinimapBlip>&)`, `OnSplitScreenLayoutChanged(EKartSplitScreenMode Mode,int32 NumPlayers,int32 PlayerIndex,FMargin SafeZonePadding)`, `OnControllerDisconnected(bool bDisconnected)`; BlueprintPure/Callable getters (`GetHUDData()`, `GetOwningKart()`), `BindToPawn(AKartPawn*)` / `Unbind`. Per-frame snapshot via `FKartHUDData`. Safe-zone padding applied on outer screen edges only.
