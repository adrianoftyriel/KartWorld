// Copyright KartWorld Studio. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "KartTypes.h"
#include "KartViewportClient.generated.h"

class UCanvas;

/**
 * Custom viewport client for 4K 60 FPS 1..4P local split-screen:
 *  - Enforces exact split-screen layouts (1P None, 2P Horizontal, 3P FavorTop, 4P Grid).
 *  - Dynamically applies the 1P / 2P / 3-4P performance CVar budget whenever player count changes.
 *  - Notifies all AKartPawn cameras and UKartHUDWidget instances of the active layout.
 *  - Renders crisp 4px dark divider borders (#0D1117) along active split-screen seams.
 */
UCLASS()
class KARTWORLD_API UKartViewportClient : public UGameViewportClient
{
	GENERATED_BODY()

public:
	UKartViewportClient(const FObjectInitializer& ObjectInitializer);

	// ---- UGameViewportClient ----
	virtual void UpdateActiveSplitscreenType() override;
	virtual void LayoutPlayers() override;
	virtual void PostRender(UCanvas* Canvas) override;

	/** Applies the 1P / 2P / 3-4P rendering scalability CVars for locked 60 FPS on XSX at 4K output. */
	UFUNCTION(BlueprintCallable, Category = "Kart|Viewport")
	void ApplySplitScreenCVars(int32 NumPlayers);

	/** Re-pushes current split-screen layout to all pawns and HUD widgets (e.g. after race grid spawn). */
	UFUNCTION(BlueprintCallable, Category = "Kart|Viewport")
	void RefreshSplitScreenNotifications();

	UFUNCTION(BlueprintPure, Category = "Kart|Viewport")
	EKartSplitScreenMode GetCurrentSplitScreenMode() const;

	UFUNCTION(BlueprintPure, Category = "Kart|Viewport")
	int32 GetLastAppliedPlayerCount() const { return LastAppliedPlayerCount; }

protected:
	static EKartSplitScreenMode PlayerCountToMode(int32 NumPlayers);
	int32 ResolveActivePlayerCount() const;
	void NotifySplitScreenLayoutChanged(EKartSplitScreenMode Mode, int32 NumPlayers);

	/** Tracks last player count for which CVars & notifications were applied. */
	int32 LastAppliedPlayerCount = 0;

	/** Divider line width in pixels rendered over split-screen seams. */
	float DividerThicknessPx = 4.0f;
};
