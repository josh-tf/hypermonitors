#include "HypermonitorsSubsystem.h"
#include "Components/SplineComponent.h"
#include "EngineUtils.h"
#include "FGBuildableSubsystem.h"
#include "FGCharacterPlayer.h"
#include "FGPlayerController.h"
#include "Hypermonitors.h"
#include "GameFramework/PlayerState.h"
#include "HypermonitorsBoard.h"
#include "HypermonitorsBuildings.h"
#include "HypermonitorsHandheld.h"
#include "Net/UnrealNetwork.h"
#include "Subsystem/SubsystemActorManager.h"
#include "TimerManager.h"

#if HYPERMONITORS_SELFTEST
#include "SelfTest.inl"
#endif

AHypermonitorsSubsystem::AHypermonitorsSubsystem()
{
    ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer;
}

AHypermonitorsSubsystem *AHypermonitorsSubsystem::Get(const UObject *Context)
{
    UWorld *World = Context ? Context->GetWorld() : nullptr;
    USubsystemActorManager *Manager = World ? World->GetSubsystem<USubsystemActorManager>() : nullptr;
    return Manager ? Manager->GetSubsystemActor<AHypermonitorsSubsystem>() : nullptr;
}

void AHypermonitorsSubsystem::BeginPlay()
{
    Super::BeginPlay();
    if (!HasAuthority())
        return;
    // A save's buildings may have begun before this; the others add themselves.
    for (TActorIterator<AHypermonitorsSensor> It(GetWorld()); It; ++It)
        if (It->HasActorBegunPlay())
            Add(*It);
    for (TActorIterator<AHypermonitorsScreen> It(GetWorld()); It; ++It)
        if (It->HasActorBegunPlay())
            Add(*It);
    UHypermonitorsWorldModule::UnlockAdded(GetWorld());
    GetWorldTimerManager().SetTimer(SampleTimer, this, &AHypermonitorsSubsystem::SampleAll, SampleSeconds, true);
    GetWorldTimerManager().SetTimer(ScreenTimer, this, &AHypermonitorsSubsystem::RebuildAll, ScreenSeconds, true);
#if HYPERMONITORS_SELFTEST
    FTimerHandle TestTimer;
    GetWorldTimerManager().SetTimer(TestTimer, FTimerDelegate::CreateWeakLambda(this, [this] { FHypermonitorsSelfTest::Run(this); }), 20.f, false);
#endif
}

void AHypermonitorsSubsystem::Add(AHypermonitorsSensor *Sensor)
{
    auto *Probe = Cast<AHypermonitorsProbe>(Sensor);
    if (Sensors.Contains(Sensor) || Probes.Contains(Probe))
        return;
    Sensor->SessionId = NextId++;
    if (Probe)
        Probes.Add(Probe);
    else
        Sensors.Add(Sensor);
}

void AHypermonitorsSubsystem::Remove(AHypermonitorsSensor *Sensor)
{
    Sensors.Remove(Sensor);
    Probes.RemoveAll([Sensor](const AHypermonitorsProbe *Each) { return Each == Sensor; });
}

AHypermonitorsSensor *AHypermonitorsSubsystem::Find(int32 Id) const
{
    for (AHypermonitorsSensor *Sensor : Sensors)
        if (IsValid(Sensor) && Sensor->SessionId == Id)
            return Sensor;
    for (AHypermonitorsProbe *Probe : Probes)
        if (IsValid(Probe) && Probe->SessionId == Id)
            return Probe;
    return nullptr;
}

void AHypermonitorsSubsystem::SampleAll()
{
    for (AHypermonitorsSensor *Sensor : Sensors)
        if (IsValid(Sensor))
            Sensor->Sample(SampleSeconds);
    for (AHypermonitorsProbe *Probe : Probes)
        if (IsValid(Probe))
            Probe->Sample(SampleSeconds);
}

void AHypermonitorsSubsystem::Sort()
{
    // The names a player sees are made on the client, so unnamed sensors go by the names of their classes, after the named ones.
    Sensors.RemoveAll([](const AHypermonitorsSensor *Sensor) { return !IsValid(Sensor); });
    Sensors.StableSort([](const AHypermonitorsSensor &A, const AHypermonitorsSensor &B) {
        const FHypermonitorsSensorSettings &SA = A.GetSettings(), &SB = B.GetSettings();
        if (const int32 Order = SA.Network.Compare(SB.Network, ESearchCase::IgnoreCase))
            return Order < 0;
        if (SA.Name.IsEmpty() != SB.Name.IsEmpty())
            return SB.Name.IsEmpty();
        if (const int32 Order = SA.Name.Compare(SB.Name, ESearchCase::IgnoreCase))
            return Order < 0;
        const FHypermonitorsReading &RA = A.GetReading(), &RB = B.GetReading();
        if (RA.Target != RB.Target)
            return GetFNameSafe(*RA.Target).LexicalLess(GetFNameSafe(*RB.Target));
        // Not by item: a belt's comes and goes, and its row would jump about.
        return A.SessionId < B.SessionId;
    });
}

void AHypermonitorsSubsystem::RebuildAll()
{
    Prune();
    if (Screens.IsEmpty() && Handhelds.IsEmpty())
        return;
    Sort();
    for (AHypermonitorsScreen *Screen : Screens)
        if (IsValid(Screen))
            Screen->Rebuild();
    RebuildHandhelds();
}

void AHypermonitorsSubsystem::RebuildHandhelds()
{
    for (AHypermonitorsHandheld *Handheld : Handhelds)
        if (IsValid(Handheld))
            Handheld->Rebuild();
}

void AHypermonitorsSubsystem::Prune()
{
    constexpr double LostSeconds = 120.; // an upgrade puts another building there within moments
    const double Now = GetWorld()->GetTimeSeconds();
    TArray<AHypermonitorsProbe *> Gone;
    for (AHypermonitorsProbe *Probe : Probes)
    {
        if (!IsValid(Probe))
            continue;
        if (IsValid(Probe->GetTarget()))
            Probe->LostAt = 0.;
        else if (Probe->LostAt == 0.)
            Probe->LostAt = Now;
        const bool bHeld = Handhelds.ContainsByPredicate([Probe](const AHypermonitorsHandheld *Each) { return IsValid(Each) && Each->GetReader() == Probe; });
        if ((!bHeld && !IsPinned(Probe)) || (Probe->LostAt > 0. && Now - Probe->LostAt > LostSeconds))
            Gone.Add(Probe);
    }
    for (AHypermonitorsProbe *Probe : Gone)
        Probe->Destroy();
}

AHypermonitorsSensor *AHypermonitorsSubsystem::ReaderOf(AFGBuildable *Building)
{
    if (!IsValid(Building) || AHypermonitorsSensor::KindOf(Building) == EHypermonitorsKind::None)
        return nullptr;
    for (AHypermonitorsSensor *Sensor : Sensors)
        if (IsValid(Sensor) && Sensor->GetTarget() == Building)
            return Sensor;
    for (AHypermonitorsProbe *Each : Probes)
        if (IsValid(Each) && Each->GetTarget() == Building)
            return Each;
    return Probe(Building);
}

AHypermonitorsProbe *AHypermonitorsSubsystem::Probe(AFGBuildable *Building)
{
    // In the middle of a belt or pipe: it counts what passes there.
    const auto *Line = Building->FindComponentByClass<USplineComponent>();
    const FTransform At(Line ? Line->GetLocationAtDistanceAlongSpline(Line->GetSplineLength() / 2.f, ESplineCoordinateSpace::World) : Building->GetActorLocation());
    auto *Buildings = AFGBuildableSubsystem::Get(GetWorld());
    auto *Out = Buildings ? Cast<AHypermonitorsProbe>(Buildings->BeginSpawnBuildable(AHypermonitorsProbe::StaticClass(), At)) : nullptr;
    if (!Out)
        return nullptr;
    Out->Attach(Building, EHypermonitorsMount::Stand);
    Out->FinishSpawning(At);
    Out->Sample(.01f); // something to show at once
    return Out;
}

TArray<AHypermonitorsSensor *> FHypermonitorsPins::Shown() const
{
    TArray<AHypermonitorsSensor *> Out;
    if (Settings.Layout == EHypermonitorsLayout::Board)
    {
        for (const FHypermonitorsTile &Tile : Tiles)
            if (Tile.Kind == EHypermonitorsTile::Sensor && IsValid(Tile.Sensor))
                Out.Add(Tile.Sensor);
    }
    else
        for (AHypermonitorsSensor *Sensor : Sensors)
            if (IsValid(Sensor))
                Out.Add(Sensor);
    return Out;
}

TArray<AHypermonitorsSensor *> AHypermonitorsSubsystem::PinsOf(const APlayerState *Player) const
{
    const FHypermonitorsPins *Of = Player ? Pins.FindByPredicate([Player](const FHypermonitorsPins &Each) { return Each.Player == Player; }) : nullptr;
    return Of ? Of->Shown() : TArray<AHypermonitorsSensor *>();
}

FHypermonitorsPins *AHypermonitorsSubsystem::DashboardOf(APlayerState *Player)
{
    if (!HasAuthority() || !Player)
        return nullptr;
    if (FHypermonitorsPins *Known = Pins.FindByPredicate([Player](const FHypermonitorsPins &Each) { return Each.Player == Player; }))
        return Known;
    Pins.RemoveAll([](const FHypermonitorsPins &Each) { return !IsValid(Each.Player); });
    FHypermonitorsPins &New = Pins.AddDefaulted_GetRef();
    New.Player = Player;
    return &New;
}

void AHypermonitorsSubsystem::Arrange(APlayerState *Player, FHypermonitorsScreenSettings Settings, const TArray<int32> &Ids, TArray<FHypermonitorsTile> Tiles)
{
    FHypermonitorsPins *Of = DashboardOf(Player);
    if (!Of)
        return;
    Of->Sensors = AHypermonitorsScreen::Take(*this, Settings, Of->Settings, Ids, Tiles, Of->Tiles, AHypermonitorsHandheld::Grid, AHypermonitorsHandheld::MaxRows);
    Of->Settings = MoveTemp(Settings);
    Of->Tiles = MoveTemp(Tiles);
    ++Of->Revision;
    RebuildHandhelds();
}

bool AHypermonitorsSubsystem::TogglePin(APlayerState *Player, AHypermonitorsSensor *Sensor)
{
    FHypermonitorsPins *Of = DashboardOf(Player);
    if (!Of || !IsValid(Sensor))
        return false;
    if (Of->Settings.Layout == EHypermonitorsLayout::Board)
    {
        if (!Of->Tiles.RemoveAll([Sensor](const FHypermonitorsTile &Tile) { return Tile.Sensor == Sensor; }))
        {
            FHypermonitorsTile Tile;
            Tile.Id = Sensor->SessionId;
            Tile.Sensor = Sensor;
            if (!HypermonitorsBoard::Add(Of->Tiles, AHypermonitorsHandheld::Grid, Tile))
                return false;
        }
    }
    else if (!Of->Sensors.Remove(Sensor))
    {
        Of->Sensors.RemoveAll([](const AHypermonitorsSensor *Each) { return !IsValid(Each); });
        if (Of->Sensors.Num() >= AHypermonitorsHandheld::MaxRows)
            return false;
        Of->Sensors.Add(Sensor);
    }
    ++Of->Revision;
    RebuildHandhelds();
    return true;
}

bool AHypermonitorsSubsystem::IsPinned(const AHypermonitorsSensor *Sensor) const
{
    // On the layout that isn't chosen now too: it comes back with that.
    return Pins.ContainsByPredicate([Sensor](const FHypermonitorsPins &Each) {
        return IsValid(Each.Player) && (Each.Sensors.Contains(Sensor) || Each.Tiles.ContainsByPredicate([Sensor](const FHypermonitorsTile &Tile) { return Tile.Sensor == Sensor; }));
    });
}

void UHypermonitorsRemoteCallObject::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UHypermonitorsRemoteCallObject, mForceNetField_UHypermonitorsRemoteCallObject);
}

UHypermonitorsRemoteCallObject *UHypermonitorsRemoteCallObject::Of(const APlayerController *Player)
{
    auto *Controller = Cast<AFGPlayerController>(const_cast<APlayerController *>(Player));
    return Controller ? Controller->GetRemoteCallObjectOfClass<UHypermonitorsRemoteCallObject>() : nullptr;
}

void UHypermonitorsRemoteCallObject::Server_ConfigureSensor_Implementation(AHypermonitorsSensor *Sensor, FHypermonitorsSensorSettings Settings)
{
    if (IsValid(Sensor))
        Sensor->Configure(MoveTemp(Settings));
}

void UHypermonitorsRemoteCallObject::Server_ConfigureScreen_Implementation(AHypermonitorsScreen *Screen, FHypermonitorsScreenSettings Settings, const TArray<int32> &Picked, const TArray<FHypermonitorsTile> &Tiles)
{
    if (IsValid(Screen))
        Screen->Configure(MoveTemp(Settings), Picked, Tiles);
}

void UHypermonitorsRemoteCallObject::Server_RequestDirectory_Implementation()
{
    AHypermonitorsSubsystem *Subsystem = AHypermonitorsSubsystem::Get(this);
    if (!Subsystem)
        return;
    Subsystem->Sort();
    TArray<AHypermonitorsSensor *> Sensors;
    for (AHypermonitorsSensor *Sensor : Subsystem->GetSensors())
        Sensors.Add(Sensor);
    for (AHypermonitorsSensor *Pinned : Subsystem->PinsOf(Asker())) // what they pinned without a sensor is theirs only
        if (Pinned->IsA<AHypermonitorsProbe>())
            Sensors.Add(Pinned);
    int32 At = 0;
    do // an empty list is an answer too
    {
        TArray<FHypermonitorsRow> Part;
        const bool bFirst = At == 0;
        for (; At < Sensors.Num() && Part.Num() < RowsPerPart; ++At)
            Part.Add(Sensors[At]->ToRow());
        Client_Directory(Part, bFirst, At >= Sensors.Num());
    } while (At < Sensors.Num());
}

void UHypermonitorsRemoteCallObject::Server_RequestHistory_Implementation(AHypermonitorsSensor *Sensor)
{
    if (IsValid(Sensor))
        Client_History(Sensor, Sensor->GetHistory());
}

void UHypermonitorsRemoteCallObject::Client_Directory_Implementation(const TArray<FHypermonitorsRow> &Part, bool bFirst, bool bLast)
{
    if (bFirst)
        Incoming.Reset();
    Incoming.Append(Part);
    if (!bLast)
        return;
    Directory = MoveTemp(Incoming);
    Incoming.Reset();
    OnDirectory.Broadcast();
}

void UHypermonitorsRemoteCallObject::Client_History_Implementation(AHypermonitorsSensor *Sensor, const TArray<float> &History) { OnHistory.Broadcast(Sensor, History); }

APlayerState *UHypermonitorsRemoteCallObject::Asker() const
{
    const AFGPlayerController *Player = GetOwnerPlayerController();
    return Player ? Player->GetPlayerState<APlayerState>() : nullptr;
}

void UHypermonitorsRemoteCallObject::Server_RequestHistoryOf_Implementation(int32 Id)
{
    const AHypermonitorsSubsystem *Subsystem = AHypermonitorsSubsystem::Get(this);
    if (const AHypermonitorsSensor *Sensor = Subsystem ? Subsystem->Find(Id) : nullptr)
        Client_HistoryOf(Id, Sensor->GetHistory(), Sensor->GetSettings().AlarmBelow, Sensor->GetSettings().AlarmAbove);
}

void UHypermonitorsRemoteCallObject::Client_HistoryOf_Implementation(int32 Id, const TArray<float> &History, float Below, float Above) { OnHistoryOf.Broadcast(Id, History, Below, Above); }

void UHypermonitorsRemoteCallObject::Server_ConfigureHandheld_Implementation(FHypermonitorsScreenSettings Settings, const TArray<int32> &Picked, const TArray<FHypermonitorsTile> &Tiles)
{
    if (auto *Subsystem = AHypermonitorsSubsystem::Get(this))
        Subsystem->Arrange(Asker(), MoveTemp(Settings), Picked, Tiles);
}

void UHypermonitorsRemoteCallObject::Server_TogglePin_Implementation(int32 Id)
{
    if (auto *Subsystem = AHypermonitorsSubsystem::Get(this))
        Subsystem->TogglePin(Asker(), Subsystem->Find(Id));
}

void UHypermonitorsRemoteCallObject::Server_Scan_Implementation(AFGBuildable *Building, bool bPin)
{
    const AFGPlayerController *Player = GetOwnerPlayerController();
    const auto *Holder = Player ? Cast<AFGCharacterPlayer>(Player->GetPawn()) : nullptr;
    if (auto *Handheld = Holder ? Cast<AHypermonitorsHandheld>(Holder->GetEquipmentInSlot(EEquipmentSlot::ES_ARMS)) : nullptr)
        Handheld->Scan(Building, bPin);
}
