#pragma once
#include "CoreMinimal.h"
#include "Equipment/FGEquipment.h"
#include "Hypermonitors.h"
#include "HypermonitorsTypes.h"
#include "Resources/FGEquipmentDescriptor.h"
#include "HypermonitorsHandheld.generated.h"

class AHypermonitorsSensor;
class UHypermonitorsDisplay;
class UStaticMeshComponent;

/** Held as the game's Object Scanner is: shows the player's dashboard, and for a while whatever it was pointed at when they scanned.
 *  The dashboard is the player's, not the item's (AHypermonitorsSubsystem), so a lost one costs nothing. */
UCLASS()
class HYPERMONITORS_API AHypermonitorsHandheld : public AFGEquipment
{
    GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
    friend class FHypermonitorsWikiCaptureTest;
#endif
  public:
    AHypermonitorsHandheld();
    /** Poses and montages from the game's Object Scanner onto our class defaults. At startup. */
    static void SetUp();
    /** The same onto each handheld: the engine doesn't copy changed defaults to actors of a C++ class. */
    virtual void PostInitProperties() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    /** Server, each second while it is held: builds Rows, and replicates them if something changed. */
    void Rebuild();
    /** Server: reads Building for ScanSeconds; nothing ends that. bPin also puts it on the dashboard or takes it off: Building, or
     *  without one what it is scanning. */
    void Scan(AFGBuildable *Building, bool bPin);
    /** What a scan says of Building, read by Reader (null: nothing to read). */
    static FHypermonitorsScan Look(const AFGBuildable *Building, const AHypermonitorsSensor *Reader);
    const AHypermonitorsSensor *GetReader() const { return Reader.Get(); }
    const TArray<int32> &GetPinned() const { return PinnedIds; }
    const TArray<int32> &GetPicked() const { return PickedIds; }
    const FHypermonitorsScreenSettings &GetSettings() const { return Settings; }
    const TArray<FHypermonitorsTile> &GetTiles() const { return Tiles; }
    const TArray<FHypermonitorsRow> &GetRows() const { return Rows; }
    /** As many as fit in one network message (AHypermonitorsScreen::RowsPerPart); 10 pages. */
    static constexpr int32 MaxRows = 50;
    static constexpr double ScanSeconds = 12.;
    static constexpr float ScanRange = 10000.f; // cm
    /** The Board layout's places across and down. */
    static const FIntPoint Grid;
    /** The display in the model, scripts/make-handheld.py: its size, and its middle from the model's origin. */
    static const FVector2D DisplaySize;
    static const FVector DisplayAt;

  protected:
    virtual void HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction Action, EDefaultEquipmentActionEvent Event) override;
    virtual void AddEquipmentActionBindings() override;
    virtual void WasEquipped_Implementation() override;
    virtual void WasUnEquipped_Implementation() override;
    virtual void OnPostCameraModeChanged_Implementation(ECameraMode Mode) override;

  private:
    friend struct FHypermonitorsSelfTest;
    /** AFGEquipment's properties that make up how it is held. */
    static const TArray<FName> HeldAs;
    void HoldAs(const AFGEquipment *Other);
    void Refresh();
    void OnPinKey();
    /** The building in front of the holder, near or far. */
    AFGBuildable *Aimed() const;
    /** On the player's side: asks the server. */
    void AskScan(AFGBuildable *Building, bool bPin);
    /** Server. */
    TWeakObjectPtr<AFGBuildable> Target;
    TWeakObjectPtr<AHypermonitorsSensor> Reader;
    double ScanEnds = 0., SortedAt = -1000.;
    int32 Revision = -1;
    bool bFull = false;
    uint32 PinBinding = 0;
    UFUNCTION()
    void OnRep_Shown() { Refresh(); }
    UPROPERTY(ReplicatedUsing = OnRep_Shown)
    TArray<FHypermonitorsRow> Rows;
    UPROPERTY(ReplicatedUsing = OnRep_Shown)
    FHypermonitorsScreenSettings Settings;
    UPROPERTY(ReplicatedUsing = OnRep_Shown)
    TArray<FHypermonitorsTile> Tiles;
    UPROPERTY(ReplicatedUsing = OnRep_Shown)
    FHypermonitorsScan Scanned;
    /** Session ids of what the dashboard shows of its own, in order; and of the pins of the other layouts while it is a Board. */
    UPROPERTY(ReplicatedUsing = OnRep_Shown)
    TArray<int32> PinnedIds;
    UPROPERTY(Replicated)
    TArray<int32> PickedIds;
    UPROPERTY(ReplicatedUsing = OnRep_Shown)
    int32 LeftOut = 0;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Model;
    UPROPERTY(Transient)
    TObjectPtr<UHypermonitorsDisplay> Display;
};

UCLASS()
class HYPERMONITORS_API UHypermonitorsHandheldDescriptor : public UFGEquipmentDescriptor
{
    GENERATED_BODY()
  public:
    void Setup(UTexture2D *Small, UTexture2D *Big);
};

/** Made at the Equipment Workshop. */
UCLASS()
class HYPERMONITORS_API UHypermonitorsHandheldRecipe : public UHypermonitorsRecipe
{
    GENERATED_BODY()
  public:
    UHypermonitorsHandheldRecipe();
};
