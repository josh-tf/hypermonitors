#pragma once
#include "Buildables/FGBuildableConveyorMonitor.h"
#include "CoreMinimal.h"
#include "HypermonitorsTypes.h"
#include "HypermonitorsBuildings.generated.h"

class UHypermonitorsDisplay;
class UStaticMeshComponent;

/** Reads the belt, pipe, machine or grid it is attached to. Its parent, the game's own belt monitor, counts belts for it
 *  (only then is mSnappedSplineBuildable set). Reading.cpp measures, Buildings.cpp is the rest. */
UCLASS()
class HYPERMONITORS_API AHypermonitorsSensor : public AFGBuildableConveyorMonitor
{
    GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
    friend class FHypermonitorsWikiCaptureTest;
#endif
  public:
    AHypermonitorsSensor();
    virtual void PostSerializedFromBlueprint(bool bBlueprintWorld = false) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    /** The game calls this when it splits or joins the belt: the target follows. */
    virtual void SetSnappedSplineBuildable(AFGBuildable *Buildable) override;
    virtual void UpdateUseState_Implementation(AFGCharacterPlayer *Player, const FVector &At, UPrimitiveComponent *Hit, FUseState &State) override;
    virtual bool IsUseable_Implementation() const override { return true; }
    virtual bool ShouldBlockInteraction_Implementation(AFGCharacterPlayer *, const FHitResult &) const override { return false; }
    virtual FText GetLookAtDecription_Implementation(AFGCharacterPlayer *Player, const FUseState &State) const override;
    virtual bool CanUseFactoryClipboard_Implementation() override { return true; }
    virtual TSubclassOf<UObject> GetClipboardMappingClass_Implementation() override;
    virtual UFGFactoryClipboardSettings *CopySettings_Implementation() override;
    virtual bool PasteSettings_Implementation(UFGFactoryClipboardSettings *Settings, AFGPlayerController *Player) override;

    /** What a sensor can be attached to, or None. Kind follows from the class alone, so it works for holograms too. */
    static EHypermonitorsKind KindOf(const AFGBuildable *Building);

    /** The numbers it can read there, the main one first. */
    static TArray<EHypermonitorsMetric> MetricsOf(const FHypermonitorsReading &Reading);
    /** The reading once for each number it doesn't show. */
    TArray<FHypermonitorsReading> Others() const;
    /** A measured rate without its noise: at its limit within 1%, never over it, and to three digits from 10,000 on. */
    static float SteadyRate(float Rate, float Most);
    /** What moves on a belt takes a few seconds to count. */
    bool IsCounting() const { return Age < 4.f && (Reading.Kind == EHypermonitorsKind::Belt || Reading.Kind == EHypermonitorsKind::Sink || Reading.Kind == EHypermonitorsKind::Flow); }

    /** Its settings with copied ones pasted on: its own name, and no alarm that was in another unit. */
    FHypermonitorsSensorSettings Pasting(const UHypermonitorsSensorClipboard &Copy) const;

    /** From the hologram, before BeginPlay. */
    void Attach(AFGBuildable *To, EHypermonitorsMount How);
    AFGBuildable *GetTarget() const { return Target; }
    EHypermonitorsMount GetMount() const { return Mount; }
    const FHypermonitorsReading &GetReading() const { return Reading; }
    const FHypermonitorsSensorSettings &GetSettings() const { return Settings; }
    /** Server. */
    void Configure(FHypermonitorsSensorSettings NewSettings);
    /** Server, every SampleSeconds: measures, and replicates if it changed noticeably. */
    void Sample(float Seconds);
    /** Server: the headline every 10 s for the last 10 minutes, oldest first. */
    const TArray<float> &GetHistory() const { return History; }
    FHypermonitorsRow ToRow() const;
    int32 SessionId = 0; // server only, from the subsystem

    /** The model for a mount; Index into Mounts. The hologram copies the components and shows the one it needs. */
    static FName MountComponent(EHypermonitorsMount How);
    virtual bool HasPanel() const { return false; }

  protected:
    friend struct FHypermonitorsSelfTest;
    /** With the four models of a panel, or the one of the sensor. */
    AHypermonitorsSensor(bool bPanel);
    /** Everywhere: only the mount's own model is drawn and solid. */
    void ShowModel();
    /** Client: the light's colour, the right mount model, and the display's contents. */
    void Refresh();
    UFUNCTION()
    void OnRep_Shown() { Refresh(); }
    /** After a paint job or a finished build effect the game puts the model's own materials back. */
    virtual void ApplyCustomizationData_Native(const FFactoryCustomizationData &Data) override;
    virtual void OnBuildEffectFinished() override;

    /** Server: looks for a building of the kind it was attached to at its place, after its own was replaced. */
    void FindTarget();
    /** Has a belt, and the chain that moves its items, count for this sensor or stop. */
    void Enlist(class AFGBuildableConveyorBase *Belt, bool bOn);
    /** Server: what FindTarget looks for later, from the target it has now. */
    void RememberTarget();
    FHypermonitorsReading Measure(float Seconds);
    float BeltRate();
    /** The rate, most and items of the belt this counts on. */
    void MeasureBelt(FHypermonitorsReading &Now, class AFGBuildableConveyorBelt &Belt);
    /** Counts on the belt that feeds a sink: the game keeps no count per sink. */
    void MeasureSink(FHypermonitorsReading &Now, class AFGBuildableFactory &Sink);
    /** Counts what the drones that dock bring and take: the game's own numbers are of the port they are paired with now. */
    void MeasurePort(FHypermonitorsReading &Now, class AFGBuildableDroneStation &Port, float Seconds);
    /** What another mod's building says it moved. */
    void MeasureFlow(FHypermonitorsReading &Now, AFGBuildable &Building, float Seconds);
    /** A minute, from a running total. */
    float FlowRate(double Total, bool bFluid, float Seconds);
    /** Puts the number the player chose in Value and Max. */
    void Choose(FHypermonitorsReading &Now, EHypermonitorsMetric Metric) const;
    /** The share of the last minute or so that a machine spent producing. */
    float DutyOf(const class AFGBuildableFactory &Machine, float Seconds);
    /** Net change a minute of what a storage holds, over the last 15 s. */
    float NetChangeOf(float Content, float Seconds);

    UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Shown)
    EHypermonitorsMount Mount = EHypermonitorsMount::Stand;
    UPROPERTY(SaveGame)
    TObjectPtr<AFGBuildable> Target;
    /** What it was attached to and where, relative to itself: on a belt's or pipe's centre line, else its own place. */
    UPROPERTY(SaveGame)
    EHypermonitorsKind TargetKind = EHypermonitorsKind::None;
    UPROPERTY(SaveGame)
    FVector Anchor = FVector::ZeroVector;
    UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Shown)
    FHypermonitorsSensorSettings Settings;
    UPROPERTY(ReplicatedUsing = OnRep_Shown)
    FHypermonitorsReading Reading;
    /** History, for clients, while the display is a graph. */
    UPROPERTY(ReplicatedUsing = OnRep_Shown)
    TArray<float> Drawn;

    /** One per mount for the monitor, one in all for the sensor. */
    UPROPERTY(VisibleAnywhere)
    TArray<TObjectPtr<UStaticMeshComponent>> Models;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UHypermonitorsDisplay>> Displays;

    TArray<float> History;
    float HistoryTimer = 0.f, Duty = -1.f, NetChange = 0.f, LastContent = -1.f, SmoothedFlow = -1.f, RetryTimer = 0.f;
    float PointsEach = 0.f, CouponsEach = 0.f; // of the items on a sink's belt, on average
    /** At a drone port: each drone's visit, and the one going on. */
    struct FVisit
    {
        float At = 0.f;
        int32 Items = 0;
    };
    TArray<FVisit> Visits;
    TWeakObjectPtr<class AFGDroneVehicle> Visitor;
    TMap<TSubclassOf<UFGItemDescriptor>, int32> VisitorCargo;
    TSet<TSubclassOf<UFGItemDescriptor>> Carried; // on the last visit
    int32 Moved = 0;
    float PortClock = 0.f;
    /** At a Flow building: its running total, each second of the last minute. */
    struct FFlowPoint
    {
        float At = 0.f;
        double Total = 0.;
    };
    TArray<FFlowPoint> Flowed;
    UPROPERTY(Transient)
    TSubclassOf<UFGItemDescriptor> FlowItem;
    float FlowClock = 0.f, FlowChanged = -1.f;
    float RetryWait = 2.f, ContentTimer = 0.f, Produced = 0.f, Measured = 0.f;
    /** Seconds since it was attached or loaded, and samples in a row that disagree with the alarm shown. */
    float Age = 0.f;
    int32 AlarmSamples = 0;
};

/** The sensor with a display of its own. */
UCLASS()
class HYPERMONITORS_API AHypermonitorsMonitor : public AHypermonitorsSensor
{
    GENERATED_BODY()
  public:
    AHypermonitorsMonitor();
    virtual bool HasPanel() const override { return true; }
};

/** The Handheld Monitor's: reads a building without a sensor. Unseen, on the server only, and not on any network. It goes when nobody
 *  scans it or has it pinned (AHypermonitorsSubsystem::Prune). */
UCLASS()
class HYPERMONITORS_API AHypermonitorsProbe : public AHypermonitorsSensor
{
    GENERATED_BODY()
  public:
    AHypermonitorsProbe();
    /** Only a pinned one. */
    virtual bool ShouldSave_Implementation() const override;
    double LostAt = 0.; // when its building went; 0 while it is there
};

/** Some of a long list's rows, on their way to clients: all of an actor goes in one message, which the engine caps at 64 KB. Unseen,
 *  owned by its screen, made by the server while the list needs it, and never saved. */
UCLASS(NotBlueprintable)
class HYPERMONITORS_API AHypermonitorsRows : public AActor
{
    GENERATED_BODY()
  public:
    AHypermonitorsRows();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    /** Players who can read the screen. */
    virtual bool IsNetRelevantFor(const AActor *RealViewer, const AActor *ViewTarget, const FVector &SrcLocation) const override;
    virtual void OnRep_Owner() override { OnRep_Rows(); }
    UPROPERTY(ReplicatedUsing = OnRep_Rows)
    TArray<FHypermonitorsRow> Rows;

  private:
    UFUNCTION()
    void OnRep_Rows();
};

/** Lists sensors. */
UCLASS()
class HYPERMONITORS_API AHypermonitorsScreen : public AFGBuildable
{
    GENERATED_BODY()
#if WITH_DEV_AUTOMATION_TESTS
    friend class FHypermonitorsWikiCaptureTest;
#endif
  public:
    AHypermonitorsScreen();
    virtual void PostSerializedFromBlueprint(bool bBlueprintWorld = false) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    virtual void UpdateUseState_Implementation(AFGCharacterPlayer *Player, const FVector &At, UPrimitiveComponent *Hit, FUseState &State) override;
    virtual bool IsUseable_Implementation() const override { return true; }
    virtual bool ShouldBlockInteraction_Implementation(AFGCharacterPlayer *, const FHitResult &) const override { return false; }
    virtual bool CanUseFactoryClipboard_Implementation() override { return true; }
    virtual TSubclassOf<UObject> GetClipboardMappingClass_Implementation() override;
    virtual UFGFactoryClipboardSettings *CopySettings_Implementation() override;
    virtual bool PasteSettings_Implementation(UFGFactoryClipboardSettings *Settings, AFGPlayerController *Player) override;

    /** From the hologram, before BeginPlay: on a floor it stands on legs. */
    void SetStanding(bool bOnFloor) { bStanding = bOnFloor; }
    const FHypermonitorsScreenSettings &GetSettings() const { return Settings; }
    /** What it shows now, in order, without the totals. */
    const TArray<FHypermonitorsRow> &GetRows() const { return Rows; }
    /** Session ids of the picked sensors, in order; empty shows the whole network. */
    const TArray<int32> &GetPicked() const { return PickedIds; }
    /** Server. */
    void Configure(FHypermonitorsScreenSettings NewSettings, const TArray<int32> &NewPicked, TArray<FHypermonitorsTile> NewTiles = {});
    const TArray<FHypermonitorsTile> &GetTiles() const { return Tiles; }
    /** Server, each second: builds Rows from the subsystem's sensors, and replicates them if something changed. */
    void Rebuild();
    /** What a client asks for, or a save held, made sound: the picked sensors that exist, and tiles that fit. For the Handheld Monitor too, as the next two. */
    static TArray<TObjectPtr<AHypermonitorsSensor>> Take(const class AHypermonitorsSubsystem &Subsystem, FHypermonitorsScreenSettings &Settings, const FHypermonitorsScreenSettings &Was, const TArray<int32> &Ids,
                                                         TArray<FHypermonitorsTile> &Tiles, const TArray<FHypermonitorsTile> &WereTiles, const FIntPoint &Grid, int32 Most);
    /** Drops tiles of sensors that are gone, and gives the others this session's ids. True if something changed. */
    static bool Renew(TArray<FHypermonitorsTile> &Tiles);
    /** The rows to show, in order. Old: those shown now. */
    static TArray<FHypermonitorsRow> List(const class AHypermonitorsSubsystem &Subsystem, const FHypermonitorsScreenSettings &Settings, const TArray<TObjectPtr<AHypermonitorsSensor>> &Picked,
                                          const TArray<FHypermonitorsTile> &Tiles, const TArray<FHypermonitorsRow> &Old, double &SortedAt, int32 Most, int32 &OutLeftOut);
    /** Names of the legs' and frame's components, for the hologram. */
    static const FName FrameName;
    static const FName LegsName;
    /** cm; and rows a page, columns. */
    FVector2D Size = FVector2D(400.f, 300.f);
    int32 RowsPerColumn = 9, Columns = 1;
    /** The Board layout's places across and down. */
    FIntPoint Grid = FIntPoint(4, 3);
    /** Rows in one network message: with the longest names and a graph each some 50 KB, under the engine's 64 KB. More go in Parts. */
    static constexpr int32 RowsPerPart = 50;
    /** Most sensors picked by hand: their ids go in one array, and the engine sends at most 2,048 of anything. A network's can be more. */
    static constexpr int32 MaxPicked = 2000;
    /** cm from which its display is drawn. */
    float Range() const { return float(Size.X * 15.); }
    /** Sorted by numbers, rows trade places this often at most, or they would dance. */
    static constexpr double SortSeconds = 10.;

  protected:
    friend struct FHypermonitorsSelfTest;
    friend class AHypermonitorsRows;
    /** Client: Rows from what has arrived. */
    void Gather();
    /** Once, when a list's parts arrive together. */
    void GatherSoon();
    bool bGathering = false;
    /** Server: Rows into Sent and Parts. */
    void Split();
    /** For the other sizes' constructors. */
    void Shape(const TCHAR *Model, const FVector2D &InSize, int32 InRowsPerColumn, int32 InColumns, const FIntPoint &InGrid);
    static void SortShown(TArray<const AHypermonitorsSensor *> &Shown, const FHypermonitorsScreenSettings &Settings, const TArray<FHypermonitorsRow> &Old, double Now, double &SortedAt);
    void Refresh();
    UFUNCTION()
    void OnRep_Shown() { Refresh(); }
    UFUNCTION()
    void OnRep_Sent() { GatherSoon(); }
    UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Shown)
    bool bStanding = false;
    UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Shown)
    FHypermonitorsScreenSettings Settings;
    /** References, so saves and Blueprints keep them right. */
    UPROPERTY(SaveGame)
    TArray<TObjectPtr<AHypermonitorsSensor>> Picked;
    UPROPERTY(Replicated)
    TArray<int32> PickedIds;
    /** All of them, on server and clients. */
    UPROPERTY()
    TArray<FHypermonitorsRow> Rows;
    /** Any of Rows. Clients far away don't have them all, but do see the frame's light. */
    UPROPERTY(ReplicatedUsing = OnRep_Shown)
    bool bInAlarm = false;
    /** The first RowsPerPart, and the rest. */
    UPROPERTY(ReplicatedUsing = OnRep_Sent)
    TArray<FHypermonitorsRow> Sent;
    UPROPERTY(Transient, ReplicatedUsing = OnRep_Sent)
    TArray<TObjectPtr<AHypermonitorsRows>> Parts;
    /** The Board layout; kept while another one is chosen. */
    UPROPERTY(SaveGame, ReplicatedUsing = OnRep_Shown)
    TArray<FHypermonitorsTile> Tiles;
    double SortedAt = -SortSeconds;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Frame;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> Legs;
    UPROPERTY(Transient)
    TObjectPtr<UHypermonitorsDisplay> Display;
};

UCLASS()
class HYPERMONITORS_API AHypermonitorsLargeScreen : public AHypermonitorsScreen
{
    GENERATED_BODY()
  public:
    AHypermonitorsLargeScreen();
};

UCLASS()
class HYPERMONITORS_API AHypermonitorsHugeScreen : public AHypermonitorsScreen
{
    GENERATED_BODY()
  public:
    AHypermonitorsHugeScreen();
};

UCLASS()
class HYPERMONITORS_API AHypermonitorsGiantScreen : public AHypermonitorsScreen
{
    GENERATED_BODY()
  public:
    AHypermonitorsGiantScreen();
};

UCLASS()
class HYPERMONITORS_API AHypermonitorsStripScreen : public AHypermonitorsScreen
{
    GENERATED_BODY()
  public:
    AHypermonitorsStripScreen();
};
