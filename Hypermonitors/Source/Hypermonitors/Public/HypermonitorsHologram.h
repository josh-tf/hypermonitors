#pragma once
#include "CoreMinimal.h"
#include "FGConstructDisqualifier.h"
#include "Hologram/FGBuildableHologram.h"
#include "HypermonitorsTypes.h"
#include "HypermonitorsHologram.generated.h"

/** Why a monitor or sensor can't go here. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsCDTarget : public UFGConstructDisqualifier
{
    GENERATED_BODY()
  public:
    UHypermonitorsCDTarget();
};

/** Why a screen can't go here. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsCDSurface : public UFGConstructDisqualifier
{
    GENERATED_BODY()
  public:
    UHypermonitorsCDSurface();
};

/** Puts monitors and sensors on belts, pipes, machines and power poles. */
UCLASS()
class HYPERMONITORS_API AHypermonitorsSensorHologram : public AFGBuildableHologram
{
    GENERATED_BODY()
  public:
    virtual void BeginPlay() override;
    virtual bool IsValidHitResult(const FHitResult &Hit) const override;
    virtual bool TrySnapToActor(const FHitResult &Hit) override;
    virtual void ConfigureActor(AFGBuildable *Building) const override;
    virtual int32 GetRotationStep() const override;
    /** A nudge would take it off what it is attached to. */
    virtual bool CanNudgeHologram() const override { return false; }
    virtual void PostConstructMessageDeserialization() override;
    /** What the build gun aims with: the game's TC_BuildGun, which its server build does not export. */
    static constexpr ECollisionChannel BuildGunChannel = ECC_GameTraceChannel5;
    /** The building a hit is on, or null. The build gun has already swapped instance managers for the real owner. */
    static AFGBuildable *BuildingAt(const FHitResult &Hit);
    /** Aimed at or just above a belt or pipe port of a machine: the middle of a panel over that port, and the way it faces. */
    static bool OverPort(const AFGBuildable &Building, const FVector &Aim, FVector &At, FVector &Out);
    /** The point on the machine's 50 cm grid nearest to Aim, on its surface there; Aim itself where the surface has a step. */
    static FVector OnSurfaceGrid(const AFGBuildable &Building, const FVector &Aim, const FVector &Normal);
    /** A panel at At on the machine's side, moved out until ribs, rails and the like don't cut into it. What is over MaxStandOff out is left. */
    static FVector InFront(const AFGBuildable &Building, const FVector &At, const FVector &Out);
    static constexpr double MaxStandOff = 100.;

  protected:
    virtual void CheckValidPlacement() override;
    virtual void CheckValidFloor() override {}
    /** Has a panel, so a model per mount; otherwise the small sensor. */
    bool HasPanel() const;
    /** Works out Mount from what it is attached to, and shows that model. */
    void ShowMount();
    /** mSnappedBuilding is what it is attached to: the game already sends that to the server. */
    EHypermonitorsMount Mount = EHypermonitorsMount::Stand;
    /** On the side of something. Sent to the server, which works out the rest of Mount itself. */
    UPROPERTY(CustomSerialization)
    bool bWall = false;
};

/** Puts screens flat on walls and any other upright surface, or on legs on a floor or the ground. */
UCLASS()
class HYPERMONITORS_API AHypermonitorsScreenHologram : public AFGBuildableHologram
{
    GENERATED_BODY()
  public:
    virtual void BeginPlay() override;
    virtual bool IsValidHitResult(const FHitResult &Hit) const override;
    virtual bool TrySnapToActor(const FHitResult &Hit) override;
    virtual void ConfigureActor(AFGBuildable *Building) const override;
    virtual int32 GetRotationStep() const override { return 15; }
    virtual void PostConstructMessageDeserialization() override;

  protected:
    virtual void CheckValidPlacement() override;
    virtual void CheckValidFloor() override {}
    void ShowLegs();
    /** Sent to the server. */
    UPROPERTY(CustomSerialization)
    bool bStanding = false;
    /** Aimed at a cliff or a ceiling. Only the aiming player's hologram knows. */
    bool bNowhere = false;
};
