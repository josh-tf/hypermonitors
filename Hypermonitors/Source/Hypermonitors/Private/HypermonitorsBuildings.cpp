#include "HypermonitorsBuildings.h"
#include "Buildables/FGBuildableCircuitSwitch.h"
#include "Buildables/FGBuildableConveyorBelt.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildablePipelineAttachment.h"
#include "Buildables/FGBuildablePowerPole.h"
#include "Algo/StableSort.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "FGConveyorChainActor.h"
#include "FGBlueprintFunctionLibrary.h"
#include "FGCharacterPlayer.h"
#include "FGPlayerController.h"
#include "FGUseableInterface.h"
#include "HypermonitorsBoard.h"
#include "HypermonitorsDisplay.h"
#include "HypermonitorsHologram.h"
#include "HypermonitorsParts.h"
#include "HypermonitorsSubsystem.h"
#include "HypermonitorsWidget.h"
#include "Materials/MaterialInterface.h"
#include "Misc/DelayedAutoRegister.h"
#include "Net/UnrealNetwork.h"
#include "Patching/NativeHookManager.h"

namespace HypermonitorsParts
{
/** Names of the light materials, by what they say. */
const TCHAR *const Good = TEXT("Good"), *const Warn = TEXT("Warn"), *const Bad = TEXT("Bad"), *const Off = TEXT("Off");

void SetLight(UStaticMeshComponent *Model, const TCHAR *Light)
{
    if (auto *Material = Asset<UMaterialInterface>(FString(TEXT("MI_HypermonitorsLight")) + Light))
        Model->SetMaterialByName(TEXT("light"), Material);
}

void SetUp(UStaticMeshComponent *Model, USceneComponent *Root, const TCHAR *Name)
{
    Model->SetupAttachment(Root);
    Model->SetStaticMesh(Mesh(Name));
    Model->SetMobility(EComponentMobility::Static);
    // Each is a draw of its own: none past 250 m, and no far shadows.
    Model->LDMaxDrawDistance = Model->CachedMaxDrawDistance = 25000.f;
    Model->bCastFarShadow = false;
}

void Show(UStaticMeshComponent *Model, bool bShown)
{
    const FName Profile = bShown ? TEXT("BlockAll") : TEXT("NoCollision");
    if (Model->GetVisibleFlag() != bShown)
        Model->SetVisibility(bShown);
    if (Model->GetCollisionProfileName() != Profile)
        Model->SetCollisionProfileName(Profile);
}

const USplineComponent *LineOf(const AFGBuildable *Building)
{
    if (const auto *Belt = Cast<AFGBuildableConveyorBelt>(Building))
        return Belt->GetSplineComponent();
    const auto *Pipe = Cast<AFGBuildablePipeline>(Building);
    return Pipe ? Pipe->GetSplineComponent() : nullptr;
}

#if !WITH_EDITOR
// The game takes a belt's monitors down with it, also when the belt is only being upgraded. Ours stay, and find the new one.
FDelayedAutoRegisterHelper KeepSensors(EDelayedRegisterRunPhase::EndOfEngineInit, [] {
    AFGBuildableConveyorBase *Belt = GetMutableDefault<AFGBuildableConveyorBelt>();
    SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGBuildableConveyorBase::GetChildDismantleActors_Implementation, Belt,
                                   [](const AFGBuildableConveyorBase *, TArray<AActor *> &Children) {
                                       Children.RemoveAll([](const AActor *Child) { return Child && Child->IsA<AHypermonitorsSensor>(); });
                                   });
});
#endif

/** Unreal compares replicated strings without case, so "iron" to "Iron" would never reach the players: a space at the end makes it differ. */
void Respell(FString &New, const FString &Old)
{
    if (New.Equals(Old, ESearchCase::IgnoreCase) && !New.Equals(Old))
        New.AppendChar(' ');
}
} // namespace HypermonitorsParts

// --- Sensors ---------------------------------------------------------------------------------------------------------------

AHypermonitorsSensor::AHypermonitorsSensor() : AHypermonitorsSensor(false)
{
    mDisplayName = NSLOCTEXT("Hypermonitors", "BuildingSensor", "Sensor");
    mDescription = NSLOCTEXT("Hypermonitors", "BuildingSensorDescription",
                             "Reads the belt, pipe, machine, storage or power pole it is on. Its light shows how it is doing, and screens list it.");
}

AHypermonitorsSensor::AHypermonitorsSensor(bool bPanel)
{
    bReplicates = true;
    mIsUseable = true;
    mInteractWidgetSoftClass = UHypermonitorsSensorWindow::StaticClass();
    mHologramClass = AHypermonitorsSensorHologram::StaticClass();
    mAllowColoring = true;
    mAllowPatterning = true;
    mShouldApplyCustomizationData = true;
    if (!RootComponent)
        SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("HypermonitorsRoot")));
    if (bPanel)
        for (const auto &[How, Name] : {TPair<EHypermonitorsMount, const TCHAR *>(EHypermonitorsMount::Belt, TEXT("PanelBelt")),
                                        TPair<EHypermonitorsMount, const TCHAR *>(EHypermonitorsMount::Pipe, TEXT("PanelPipe")),
                                        TPair<EHypermonitorsMount, const TCHAR *>(EHypermonitorsMount::Wall, TEXT("PanelWall")),
                                        TPair<EHypermonitorsMount, const TCHAR *>(EHypermonitorsMount::Stand, TEXT("PanelStand"))})
        {
            auto *Model = CreateDefaultSubobject<UStaticMeshComponent>(MountComponent(How));
            HypermonitorsParts::SetUp(Model, RootComponent, Name);
            Models.Add(Model); // by EHypermonitorsMount
        }
    else
    {
        auto *Model = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ModelSensor"));
        HypermonitorsParts::SetUp(Model, RootComponent, TEXT("Sensor"));
        Models.Add(Model);
    }
    ShowModel();
}

AHypermonitorsMonitor::AHypermonitorsMonitor() : Super(true)
{
    mDisplayName = NSLOCTEXT("Hypermonitors", "BuildingMonitor", "Inline Monitor");
    mDescription = NSLOCTEXT("Hypermonitors", "BuildingMonitorDescription",
                             "Reads the belt, pipe, machine, storage or power pole it is on, and shows it on its own display. Screens list it too.");
}

AHypermonitorsProbe::AHypermonitorsProbe()
{
    bReplicates = false;
    SetHidden(true);
    SetActorEnableCollision(false);
}

bool AHypermonitorsProbe::ShouldSave_Implementation() const
{
    const auto *Subsystem = AHypermonitorsSubsystem::Get(this);
    return Subsystem && Subsystem->IsPinned(this);
}

FName AHypermonitorsSensor::MountComponent(EHypermonitorsMount How)
{
    switch (How)
    {
    case EHypermonitorsMount::Belt:
        return TEXT("ModelBelt");
    case EHypermonitorsMount::Pipe:
        return TEXT("ModelPipe");
    case EHypermonitorsMount::Wall:
        return TEXT("ModelWall");
    default:
        return TEXT("ModelStand");
    }
}

void AHypermonitorsSensor::ShowModel()
{
    for (int32 Index = 0; Index < Models.Num(); ++Index)
        if (Models[Index])
            HypermonitorsParts::Show(Models[Index], Models.Num() == 1 || Index == int32(Mount));
}

void AHypermonitorsSensor::PostSerializedFromBlueprint(bool bBlueprintWorld)
{
    Super::PostSerializedFromBlueprint(bBlueprintWorld);
    ShowModel(); // a Blueprint's preview copies buildings that never begin play
}

void AHypermonitorsSensor::BeginPlay()
{
    ShowModel(); // before the game works out its bounds from what is solid
    // The parent counts what passes on a belt, and on the server takes itself down without one.
    if (HasAuthority() && !IsValid(mSnappedSplineBuildable) && IsValid(Target))
        SetSnappedSplineBuildable(Target);
    if (!HasAuthority() || IsValid(mSnappedSplineBuildable))
        Super::BeginPlay();
    else
    {
        AFGBuildable::BeginPlay();
        UFGBlueprintFunctionLibrary::AddStaticSignificance(this);
    }
    if (HasAuthority())
    {
        if (!IsValid(Target))
            Target = mSnappedSplineBuildable;
        if (auto *Subsystem = AHypermonitorsSubsystem::Get(this))
            Subsystem->Add(this);
    }
    Refresh();
}

void AHypermonitorsSensor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority())
        if (auto *Subsystem = AHypermonitorsSubsystem::Get(this))
            Subsystem->Remove(this);
    Super::EndPlay(Reason);
}

void AHypermonitorsSensor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHypermonitorsSensor, Mount);
    DOREPLIFETIME(AHypermonitorsSensor, Settings);
    DOREPLIFETIME(AHypermonitorsSensor, Reading);
    DOREPLIFETIME(AHypermonitorsSensor, Drawn);
}

void AHypermonitorsSensor::Attach(AFGBuildable *To, EHypermonitorsMount How)
{
    Mount = How;
    Target = To;
    SetSnappedSplineBuildable(To);
}

void AHypermonitorsSensor::SetSnappedSplineBuildable(AFGBuildable *Buildable)
{
    if (!Cast<AFGBuildableConveyorBelt>(Buildable))
        return; // the parent takes nothing else, and crashes on it
    Super::SetSnappedSplineBuildable(Buildable);
    if (KindOf(Target) != EHypermonitorsKind::Sink) // that one only counts on the belt
        Target = Buildable;
}

void AHypermonitorsSensor::RememberTarget()
{
    TargetKind = KindOf(Target);
    const USplineComponent *Line = HypermonitorsParts::LineOf(Target);
    Anchor = GetActorTransform().InverseTransformPosition(Line ? Line->FindLocationClosestToWorldLocation(GetActorLocation(), ESplineCoordinateSpace::World)
                                                              : Target->GetCachedBounds().GetCenter()); // a neighbour doesn't stand there
}

void AHypermonitorsSensor::Enlist(AFGBuildableConveyorBase *Belt, bool bOn)
{
    // What its RegisterThroughputMonitor and UnregisterThroughputMonitor do: the modding project's release builds lack both.
    AFGConveyorChainActor *Chain = Belt->GetConveyorChainActor();
    if (bOn)
    {
        Belt->mAttachedThroughputMonitors.AddUnique(this);
        if (Chain)
            Chain->RegisterConveyorMonitor(this);
    }
    else
    {
        Belt->mAttachedThroughputMonitors.Remove(this);
        if (Chain)
            Chain->UnregisterConveyorMonitor(this);
    }
    Belt->FlushNetDormancy();
}

void AHypermonitorsSensor::FindTarget()
{
    // Let go of the old belt first.
    if (IsValid(mConveyorBase))
        Enlist(mConveyorBase, false);
    mConveyorBase = nullptr;
    mSnappedSplineBuildable = nullptr;

    TArray<UClass *> Classes;
    if (TargetKind == EHypermonitorsKind::Belt)
        Classes = {AFGBuildableConveyorBelt::StaticClass()};
    else if (TargetKind == EHypermonitorsKind::Pipe) // a junction put in where a pipe was reads the same flow
        Classes = {AFGBuildablePipeline::StaticClass(), AFGBuildablePipelineAttachment::StaticClass()};
    else if (TargetKind == EHypermonitorsKind::Grid)
        Classes = {AFGBuildablePowerPole::StaticClass(), AFGBuildableCircuitSwitch::StaticClass()};
    else if (TargetKind == EHypermonitorsKind::Flow) // can be a splitter's child, which is no factory
        Classes = {AFGBuildable::StaticClass()};
    else
        Classes = {AFGBuildableFactory::StaticClass()};

    const FVector At = GetActorTransform().TransformPosition(Anchor);
    AFGBuildable *Found = nullptr;
    double Nearest = TNumericLimits<double>::Max();
    // ponytail: a walk over every building of the kind; Sample backs off to one each 30 s for a target that never comes back.
    for (UClass *Class : Classes)
        for (TActorIterator<AFGBuildable> It(GetWorld(), Class); It; ++It)
        {
            if (!It->HasActorBegunPlay() || It->GetIsDismantled() || It->IsAboutToBeDismantled() || KindOf(*It) != TargetKind)
                continue;
            double Away = 0.;
            if (const USplineComponent *Line = HypermonitorsParts::LineOf(*It))
            {
                if (FVector::Dist(It->GetActorLocation(), At) > Line->GetSplineLength() + 40.)
                    continue;
                Away = FVector::Dist(Line->FindLocationClosestToWorldLocation(At, ESplineCoordinateSpace::World), At);
                if (Away > 40.)
                    continue;
            }
            else
            {
                const FBox Bounds = It->GetCachedBounds();
                if (!Bounds.ExpandBy(30.).IsInside(At))
                    continue;
                Away = FVector::Dist(Bounds.GetCenter(), At);
            }
            if (Away < Nearest)
            {
                Nearest = Away;
                Found = *It;
            }
        }
    if (!Found)
        return;
    Target = Found;
    RetryTimer = 0.f;
    RetryWait = 2.f;
    Age = 0.f;
    Duty = LastContent = -1.f;
    Visits.Reset();
    Visitor = nullptr;
    Moved = 0;
    PortClock = 0.f;
    Flowed.Reset();
    SmoothedFlow = -1.f;
    FlowItem = nullptr;
    FlowChanged = -1.f;
    if (auto *Belt = Cast<AFGBuildableConveyorBelt>(Found))
    {
        SetSnappedSplineBuildable(Belt);
        InitializeOffset(true);
        Enlist(Belt, true);
    }
}

void AHypermonitorsSensor::Configure(FHypermonitorsSensorSettings NewSettings)
{
    if (!HasAuthority())
        return;
    NewSettings.Clean();
    HypermonitorsParts::Respell(NewSettings.Name, Settings.Name);
    if (NewSettings.Metric != Settings.Metric) // another number: the old ones say nothing about it
    {
        History.Reset();
        HistoryTimer = Age = 0.f;
        Reading.Alarm = EHypermonitorsAlarm::None;
    }
    Settings = MoveTemp(NewSettings);
    Drawn = Settings.Face == EHypermonitorsFace::Graph ? History : TArray<float>();
    FlushNetDormancy();
    Refresh();
}

FHypermonitorsRow AHypermonitorsSensor::ToRow() const
{
    FHypermonitorsRow Row;
    Row.Id = SessionId;
    Row.Name = Settings.Name;
    Row.Network = Settings.Network;
    Row.Reading = Reading;
    Row.Face = Settings.Face;
    return Row;
}

void AHypermonitorsSensor::Refresh()
{
    if (GetNetMode() == NM_DedicatedServer || !HasActorBegunPlay())
        return;
    ShowModel();
    using namespace HypermonitorsParts;
    const TCHAR *Light = Reading.Alarm != EHypermonitorsAlarm::None || Reading.IsOut() ? Bad
                         : Reading.Kind == EHypermonitorsKind::None                                                    ? Off
                         : Reading.IsStopped()                                                                         ? Warn
                                                                                                                       : Good;
    for (UStaticMeshComponent *Model : Models)
        if (Model)
            SetLight(Model, Light);
    if (!HasPanel())
        return;
    if (Displays.IsEmpty())
    {
        // docs/design.md, "Axes", and half a centimetre in front of it.
        const bool bBelt = Mount == EHypermonitorsMount::Belt, bWall = Mount == EHypermonitorsMount::Wall;
        const double Out = (bBelt ? 118. : bWall ? 12. : 8.) + 0.5;
        const double Up = bBelt ? 60. : Mount == EHypermonitorsMount::Pipe ? 145. : bWall ? 0. : 120.;
        const FVector2D Size(140., 70.);
        Displays.Add(UHypermonitorsDisplay::Make(this, FVector(0., Out, Up), 0.f, Size, 4000.f));
        if (!bWall)
            Displays.Add(UHypermonitorsDisplay::Make(this, FVector(0., -Out, Up), 180.f, Size, 4000.f));
    }
    for (UHypermonitorsDisplay *Display : Displays)
        if (Display)
            Display->ShowSensor(Settings.Name, Reading, Settings.Face, Drawn, Settings);
}

void AHypermonitorsSensor::ApplyCustomizationData_Native(const FFactoryCustomizationData &Data)
{
    Super::ApplyCustomizationData_Native(Data);
    Refresh();
}

void AHypermonitorsSensor::OnBuildEffectFinished()
{
    Super::OnBuildEffectFinished();
    Refresh();
}

void AHypermonitorsSensor::UpdateUseState_Implementation(AFGCharacterPlayer *, const FVector &, UPrimitiveComponent *, FUseState &State)
{
    State.SetUseState(UFGUseState_Valid::StaticClass());
}

FText AHypermonitorsSensor::GetLookAtDecription_Implementation(AFGCharacterPlayer *Player, const FUseState &State) const
{
    // The game's prompt first: its key only draws in at the start of the block.
    TArray<FString> Lines = {Super::GetLookAtDecription_Implementation(Player, State).ToString(), HypermonitorsText::Name(Settings.Name, Reading).ToString()};
    if (Reading.Kind != EHypermonitorsKind::None)
        Lines.Add(HypermonitorsText::Value(Reading).ToString());
    Lines.Add(HypermonitorsText::Detail(Reading).ToString());
    Lines.RemoveAll([](const FString &Line) { return Line.IsEmpty(); });
    return FText::FromString(FString::Join(Lines, TEXT("\n")));
}

TSubclassOf<UObject> AHypermonitorsSensor::GetClipboardMappingClass_Implementation() { return AHypermonitorsSensor::StaticClass(); }

UFGFactoryClipboardSettings *AHypermonitorsSensor::CopySettings_Implementation()
{
    auto *Copy = NewObject<UHypermonitorsSensorClipboard>();
    Copy->Settings = Settings;
    Copy->Kind = Reading.Kind;
    return Copy;
}

FHypermonitorsSensorSettings AHypermonitorsSensor::Pasting(const UHypermonitorsSensorClipboard &Copy) const
{
    FHypermonitorsSensorSettings New = Copy.Settings;
    New.Name = Settings.Name; // two sensors of one name would only confuse
    const bool bHas = MetricsOf(Reading).Contains(New.Metric);
    if (Reading.Kind != EHypermonitorsKind::None && (!bHas || Copy.Kind != Reading.Kind))
    {
        New.AlarmBelow = New.AlarmAbove = -1.f;
        if (!bHas)
            New.Metric = EHypermonitorsMetric::Main;
    }
    return New;
}

bool AHypermonitorsSensor::PasteSettings_Implementation(UFGFactoryClipboardSettings *Pasted, AFGPlayerController *Player)
{
    const auto *Copy = Cast<UHypermonitorsSensorClipboard>(Pasted);
    auto *Remote = UHypermonitorsRemoteCallObject::Of(Player);
    if (!Copy || !Remote)
        return false;
    Remote->Server_ConfigureSensor(this, Pasting(*Copy));
    return true;
}

// --- Screens ---------------------------------------------------------------------------------------------------------------

const FName AHypermonitorsScreen::FrameName(TEXT("ModelFrame")), AHypermonitorsScreen::LegsName(TEXT("ModelLegs"));

// What the build menu says of a screen: its size in metres, then what every screen does.
static FText ScreenInfo(const FVector2D &Size)
{
    return FText::Format(NSLOCTEXT("Hypermonitors", "BuildingScreenDescription",
                                   "{0} x {1} m. Lists the monitors and sensors of a network, or the ones you pick. Goes on a wall or a floor."),
                         FText::AsNumber(FMath::RoundToInt(Size.X / 100.)), FText::AsNumber(FMath::RoundToInt(Size.Y / 100.)));
}

AHypermonitorsScreen::AHypermonitorsScreen()
{
    bReplicates = true;
    mIsUseable = true;
    mInteractWidgetSoftClass = UHypermonitorsScreenWindow::StaticClass();
    mHologramClass = AHypermonitorsScreenHologram::StaticClass();
    mAllowColoring = true;
    mAllowPatterning = true;
    mShouldApplyCustomizationData = true;
    mDisplayName = NSLOCTEXT("Hypermonitors", "BuildingScreen", "Monitor Screen");
    mDescription = ScreenInfo(Size);
    if (!RootComponent)
        SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("HypermonitorsRoot")));
    Frame = CreateDefaultSubobject<UStaticMeshComponent>(FrameName);
    HypermonitorsParts::SetUp(Frame, RootComponent, TEXT("Screen"));
    HypermonitorsParts::Show(Frame, true);
    Legs = CreateDefaultSubobject<UStaticMeshComponent>(LegsName);
    HypermonitorsParts::SetUp(Legs, RootComponent, TEXT("ScreenLegs"));
    HypermonitorsParts::Show(Legs, false);
}

void AHypermonitorsScreen::Shape(const TCHAR *Model, const FVector2D &InSize, int32 InRowsPerColumn, int32 InColumns, const FIntPoint &InGrid)
{
    Size = InSize;
    mDescription = ScreenInfo(Size);
    RowsPerColumn = InRowsPerColumn;
    Columns = InColumns;
    Grid = InGrid;
    Frame->SetStaticMesh(HypermonitorsParts::Mesh(Model));
    Legs->SetStaticMesh(HypermonitorsParts::Mesh(*(FString(Model) + TEXT("Legs"))));
    for (UStaticMeshComponent *Each : {Frame.Get(), Legs.Get()}) // seen from as far as its display is
        Each->LDMaxDrawDistance = Each->CachedMaxDrawDistance = FMath::Max(25000.f, float(Size.X * 20.));
}

AHypermonitorsLargeScreen::AHypermonitorsLargeScreen()
{
    mDisplayName = NSLOCTEXT("Hypermonitors", "BuildingLargeScreen", "Large Monitor Screen");
    Shape(TEXT("ScreenLarge"), FVector2D(800., 400.), 12, 2, FIntPoint(8, 4));
}
AHypermonitorsHugeScreen::AHypermonitorsHugeScreen()
{
    mDisplayName = NSLOCTEXT("Hypermonitors", "BuildingHugeScreen", "Huge Monitor Screen");
    Shape(TEXT("ScreenHuge"), FVector2D(1600., 800.), 24, 3, FIntPoint(12, 6));
}
AHypermonitorsGiantScreen::AHypermonitorsGiantScreen()
{
    mDisplayName = NSLOCTEXT("Hypermonitors", "BuildingGiantScreen", "Giant Monitor Screen");
    Shape(TEXT("ScreenGiant"), FVector2D(3200., 1600.), 24, 3, FIntPoint(12, 6));
    mDescription = FText::Format(NSLOCTEXT("Hypermonitors", "BuildingGiantScreenDescription", "{0} Shows as much as the Huge one, readable from twice as far."), mDescription);
}
AHypermonitorsStripScreen::AHypermonitorsStripScreen()
{
    mDisplayName = NSLOCTEXT("Hypermonitors", "BuildingStripScreen", "Strip Monitor Screen");
    Shape(TEXT("ScreenStrip"), FVector2D(800., 100.), 3, 2, FIntPoint(12, 1));
}

void AHypermonitorsScreen::PostSerializedFromBlueprint(bool bBlueprintWorld)
{
    Super::PostSerializedFromBlueprint(bBlueprintWorld);
    HypermonitorsParts::Show(Legs, bStanding);
}

void AHypermonitorsScreen::BeginPlay()
{
    HypermonitorsParts::Show(Legs, bStanding); // before the game works out its bounds from what is solid
    Super::BeginPlay();
    if (HasAuthority())
        if (auto *Subsystem = AHypermonitorsSubsystem::Get(this))
            Subsystem->Add(this);
    Refresh();
}

void AHypermonitorsScreen::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority())
        if (auto *Subsystem = AHypermonitorsSubsystem::Get(this))
            Subsystem->Remove(this);
    if (HasAuthority())
        for (AHypermonitorsRows *Part : Parts)
            if (IsValid(Part))
                Part->Destroy();
    Super::EndPlay(Reason);
}

void AHypermonitorsScreen::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHypermonitorsScreen, bStanding);
    DOREPLIFETIME(AHypermonitorsScreen, Settings);
    DOREPLIFETIME(AHypermonitorsScreen, PickedIds);
    DOREPLIFETIME(AHypermonitorsScreen, bInAlarm);
    DOREPLIFETIME(AHypermonitorsScreen, Sent);
    DOREPLIFETIME(AHypermonitorsScreen, Parts);
    DOREPLIFETIME(AHypermonitorsScreen, Tiles);
}

AHypermonitorsRows::AHypermonitorsRows()
{
    bReplicates = true;
    SetNetUpdateFrequency(2.f); // the rows change once a second
}

void AHypermonitorsRows::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHypermonitorsRows, Rows);
}

bool AHypermonitorsRows::IsNetRelevantFor(const AActor *, const AActor *, const FVector &SrcLocation) const
{
    const auto *Screen = Cast<AHypermonitorsScreen>(GetOwner());
    return Screen && FVector::DistSquared(SrcLocation, Screen->GetActorLocation()) < FMath::Square(Screen->Range() * 1.3); // there before it is drawn
}

void AHypermonitorsRows::OnRep_Rows()
{
    if (auto *Screen = Cast<AHypermonitorsScreen>(GetOwner()))
        Screen->GatherSoon();
}

void AHypermonitorsScreen::GatherSoon()
{
    if (bGathering)
        return;
    bGathering = true;
    GetWorldTimerManager().SetTimerForNextTick(this, &AHypermonitorsScreen::Gather);
}

void AHypermonitorsScreen::Gather()
{
    bGathering = false;
    Rows = Sent;
    for (const AHypermonitorsRows *Part : Parts)
        if (IsValid(Part)) // or not here yet
            Rows.Append(Part->Rows);
    Refresh();
}

void AHypermonitorsScreen::Split()
{
    // In single player too: the game can be opened to others later, and nothing may change after that.
    Sent = TArray<FHypermonitorsRow>(Rows.GetData(), FMath::Min(Rows.Num(), RowsPerPart));
    const int32 Needed = FMath::Max(0, FMath::DivideAndRoundUp(Rows.Num(), RowsPerPart) - 1);
    while (Parts.Num() > Needed)
        if (AHypermonitorsRows *Part = Parts.Pop(); IsValid(Part))
            Part->Destroy();
    Parts.SetNum(Needed);
    for (int32 Index = 0; Index < Needed; ++Index)
    {
        if (!IsValid(Parts[Index]))
        {
            FActorSpawnParameters Spawn;
            Spawn.Owner = this;
            Spawn.ObjectFlags |= RF_Transient;
            Parts[Index] = GetWorld()->SpawnActor<AHypermonitorsRows>(Spawn);
        }
        const int32 First = (Index + 1) * RowsPerPart;
        TArray<FHypermonitorsRow> Part(Rows.GetData() + First, FMath::Min(Rows.Num() - First, RowsPerPart));
        if (Parts[Index] && FHypermonitorsRow::Differ(Part, Parts[Index]->Rows))
        {
            Parts[Index]->Rows = MoveTemp(Part);
            Parts[Index]->ForceNetUpdate(); // along with Sent, or a row that moved between them shows twice or not at all
        }
    }
}

TArray<TObjectPtr<AHypermonitorsSensor>> AHypermonitorsScreen::Take(const AHypermonitorsSubsystem &Subsystem, FHypermonitorsScreenSettings &Settings, const FHypermonitorsScreenSettings &Was, const TArray<int32> &Ids,
                                                                    TArray<FHypermonitorsTile> &Tiles, const TArray<FHypermonitorsTile> &WereTiles, const FIntPoint &Grid, int32 Most)
{
    Settings.Clean();
    HypermonitorsParts::Respell(Settings.Title, Was.Title);
    TArray<TObjectPtr<AHypermonitorsSensor>> Picked;
    for (int32 Index = 0; Index < Ids.Num() && Index < Most; ++Index)
        if (AHypermonitorsSensor *Sensor = Subsystem.Find(Ids[Index]))
            Picked.AddUnique(Sensor);
    HypermonitorsBoard::Clean(Tiles, Grid);
    Tiles.RemoveAll([&Subsystem](FHypermonitorsTile &Tile) {
        Tile.Sensor = Tile.Kind == EHypermonitorsTile::Sensor ? Subsystem.Find(Tile.Id) : nullptr;
        return Tile.Kind == EHypermonitorsTile::Sensor && !Tile.Sensor;
    });
    for (int32 Index = 0; Index < Tiles.Num() && Index < WereTiles.Num(); ++Index)
        HypermonitorsParts::Respell(Tiles[Index].Text, WereTiles[Index].Text);
    return Picked;
}

void AHypermonitorsScreen::Configure(FHypermonitorsScreenSettings NewSettings, const TArray<int32> &NewPicked, TArray<FHypermonitorsTile> NewTiles)
{
    const AHypermonitorsSubsystem *Subsystem = AHypermonitorsSubsystem::Get(this);
    if (!HasAuthority() || !Subsystem)
        return;
    Picked = Take(*Subsystem, NewSettings, Settings, NewPicked, NewTiles, Tiles, Grid, MaxPicked);
    Settings = MoveTemp(NewSettings);
    Tiles = MoveTemp(NewTiles);
    SortedAt = -SortSeconds;
    FlushNetDormancy();
    Rebuild();
    Refresh();
}

void AHypermonitorsScreen::SortShown(TArray<const AHypermonitorsSensor *> &Shown, const FHypermonitorsScreenSettings &Settings, const TArray<FHypermonitorsRow> &Old, double Now, double &SortedAt)
{
    using enum EHypermonitorsSort;
    const EHypermonitorsSort By = Settings.Sort;
    if (By != Name && By != Type)
    {
        // Between sorts everything keeps its place; new ones go last.
        const bool bKeep = Now - SortedAt < SortSeconds;
        if (!bKeep)
            SortedAt = Now;
        TMap<int32, int32> Places;
        for (int32 Index = 0; bKeep && Index < Old.Num(); ++Index)
            Places.Add(Old[Index].Id, Index);
        Algo::StableSortBy(Shown, [By, bKeep, &Places](const AHypermonitorsSensor *Sensor) {
            const FHypermonitorsReading &Of = Sensor->GetReading();
            const int32 *Place = Places.Find(Sensor->SessionId);
            if (bKeep)
                return Place ? float(*Place) : MAX_flt;
            const bool bShare = By == Fullest || By == Emptiest;
            const float Number = bShare ? Of.Share() : Of.Value;
            if (Of.Kind == EHypermonitorsKind::None || (bShare && Number < 0.f)) // nothing to go by: last
                return MAX_flt;
            return By == Highest || By == Fullest ? -Number : Number;
        });
    }
    else if (By == Type)
        Algo::StableSortBy(Shown, [](const AHypermonitorsSensor *Sensor) { return Sensor->GetReading().Kind == EHypermonitorsKind::None ? MAX_uint8 : uint8(Sensor->GetReading().Kind); });
    if (Settings.bAlarmsFirst && Settings.Layout != EHypermonitorsLayout::Board) // a Board's lists do that each for itself
        Algo::StableSortBy(Shown, [](const AHypermonitorsSensor *Sensor) { return Sensor->GetReading().Alarm == EHypermonitorsAlarm::None; });
}

bool AHypermonitorsScreen::Renew(TArray<FHypermonitorsTile> &Tiles)
{
    bool bChanged = Tiles.RemoveAll([](const FHypermonitorsTile &Tile) { return Tile.Kind == EHypermonitorsTile::Sensor && !IsValid(Tile.Sensor); }) > 0;
    for (FHypermonitorsTile &Tile : Tiles)
        if (Tile.Kind == EHypermonitorsTile::Sensor && Tile.Id != Tile.Sensor->SessionId) // loaded, or from a Blueprint
        {
            Tile.Id = Tile.Sensor->SessionId;
            bChanged = true;
        }
    return bChanged;
}

TArray<FHypermonitorsRow> AHypermonitorsScreen::List(const AHypermonitorsSubsystem &Subsystem, const FHypermonitorsScreenSettings &Settings, const TArray<TObjectPtr<AHypermonitorsSensor>> &Picked,
                                                     const TArray<FHypermonitorsTile> &Tiles, const TArray<FHypermonitorsRow> &Old, double &SortedAt, int32 Most, int32 &OutLeftOut)
{
    const auto OnNetwork = [](const AHypermonitorsSensor *Sensor, const FString &Network) { return Sensor->GetSettings().Network.TrimEnd().Equals(Network.TrimEnd(), ESearchCase::IgnoreCase); };
    TArray<const AHypermonitorsSensor *> Shown;
    TSet<const AHypermonitorsSensor *> Own, Graphs; // a Board's: with a tile, and drawn as a graph
    const bool bBoard = Settings.Layout == EHypermonitorsLayout::Board;
    if (bBoard)
    {
        for (const FHypermonitorsTile &Tile : Tiles)
            if (Tile.Kind == EHypermonitorsTile::Sensor && IsValid(Tile.Sensor))
            {
                Own.Add(Tile.Sensor);
                if ((Tile.bOwnLook ? Tile.Look : Tile.Sensor->GetSettings().Face) == EHypermonitorsFace::Graph)
                    Graphs.Add(Tile.Sensor);
            }
        for (const AHypermonitorsSensor *Sensor : Subsystem.GetSensors())
            if (IsValid(Sensor) && (Own.Contains(Sensor) || Tiles.ContainsByPredicate([&](const FHypermonitorsTile &Tile) {
                    return (Tile.Kind == EHypermonitorsTile::List || Tile.Kind == EHypermonitorsTile::Totals) && OnNetwork(Sensor, Tile.Text);
                })))
                Shown.Add(Sensor);
        for (const AHypermonitorsSensor *Sensor : Own) // a probe is on no network
            Shown.AddUnique(Sensor);
    }
    else if (Picked.Num())
    {
        for (const AHypermonitorsSensor *Sensor : Picked)
            if (IsValid(Sensor))
                Shown.Add(Sensor);
    }
    else
        for (const AHypermonitorsSensor *Sensor : Subsystem.GetSensors())
            if (IsValid(Sensor) && (Settings.bAllNetworks || OnNetwork(Sensor, Settings.Network)))
                Shown.Add(Sensor);
    SortShown(Shown, Settings, Old, Subsystem.GetWorld()->GetTimeSeconds(), SortedAt);
    OutLeftOut = FMath::Max(0, Shown.Num() - Most);
    for (int32 Index = Shown.Num(); --Index >= 0 && Shown.Num() > Most;) // never one with a tile: a grid has fewer places
        if (!Own.Contains(Shown[Index]))
            Shown.RemoveAt(Index);

    TArray<FHypermonitorsRow> Out;
    for (int32 Index = 0; Index < Shown.Num(); ++Index)
    {
        FHypermonitorsRow &Row = Out.Add_GetRef(Shown[Index]->ToRow());
        if (bBoard ? Graphs.Contains(Shown[Index]) : Row.Face == EHypermonitorsFace::Graph)
            Row.History = Shown[Index]->GetHistory();
    }
    return Out;
}

void AHypermonitorsScreen::Rebuild()
{
    const AHypermonitorsSubsystem *Subsystem = AHypermonitorsSubsystem::Get(this);
    if (!HasAuthority() || !Subsystem)
        return;
    Picked.RemoveAll([](const AHypermonitorsSensor *Sensor) { return !IsValid(Sensor); });
    TArray<int32> Ids;
    for (const AHypermonitorsSensor *Sensor : Picked)
        Ids.Add(Sensor->SessionId);
    const bool bRenewed = Renew(Tiles);
    int32 More = 0; // none: it takes them all
    TArray<FHypermonitorsRow> Now = List(*Subsystem, Settings, Picked, Tiles, Rows, SortedAt, MAX_int32, More);
    if (!bRenewed && Ids == PickedIds && !FHypermonitorsRow::Differ(Now, Rows))
        return;
    PickedIds = MoveTemp(Ids);
    FHypermonitorsRow::Settle(Now, Rows);
    Rows = MoveTemp(Now);
    bInAlarm = Rows.ContainsByPredicate([](const FHypermonitorsRow &Row) { return Row.Reading.Alarm != EHypermonitorsAlarm::None; });
    Split();
    FlushNetDormancy();
    Refresh();
}

void AHypermonitorsScreen::Refresh()
{
    if (GetNetMode() == NM_DedicatedServer || !HasActorBegunPlay())
        return;
    using namespace HypermonitorsParts;
    Show(Legs, bStanding);
    SetLight(Frame, bInAlarm ? Bad : Rows.IsEmpty() ? Off : Good);
    // The model's frame is 10 cm wide and its face 14 cm out from the wall.
    if (!Display)
        Display = UHypermonitorsDisplay::Make(this, FVector(0., 14.5, 0.), 0.f, Size - FVector2D(20., 20.), Range());
    if (Display)
        Display->ShowScreen(Settings, Rows, RowsPerColumn, Columns, Tiles, Grid);
}

void AHypermonitorsScreen::UpdateUseState_Implementation(AFGCharacterPlayer *, const FVector &, UPrimitiveComponent *, FUseState &State)
{
    State.SetUseState(UFGUseState_Valid::StaticClass());
}

TSubclassOf<UObject> AHypermonitorsScreen::GetClipboardMappingClass_Implementation() { return AHypermonitorsScreen::StaticClass(); }

UFGFactoryClipboardSettings *AHypermonitorsScreen::CopySettings_Implementation()
{
    auto *Copy = NewObject<UHypermonitorsScreenClipboard>();
    Copy->Settings = Settings;
    Copy->Picked = PickedIds;
    Copy->Tiles = Tiles;
    return Copy;
}

bool AHypermonitorsScreen::PasteSettings_Implementation(UFGFactoryClipboardSettings *Pasted, AFGPlayerController *Player)
{
    const auto *Copy = Cast<UHypermonitorsScreenClipboard>(Pasted);
    auto *Remote = UHypermonitorsRemoteCallObject::Of(Player);
    if (!Copy || !Remote)
        return false;
    Remote->Server_ConfigureScreen(this, Copy->Settings, Copy->Picked, Copy->Tiles);
    return true;
}
