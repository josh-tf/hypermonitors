#include "HypermonitorsSubsystem.h"
#include "EngineUtils.h"
#include "FGPlayerController.h"
#include "Hypermonitors.h"
#include "HypermonitorsBuildings.h"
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
    if (Sensors.Contains(Sensor))
        return;
    Sensor->SessionId = NextId++;
    Sensors.Add(Sensor);
}

void AHypermonitorsSubsystem::Remove(AHypermonitorsSensor *Sensor) { Sensors.Remove(Sensor); }

AHypermonitorsSensor *AHypermonitorsSubsystem::Find(int32 Id) const
{
    for (AHypermonitorsSensor *Sensor : Sensors)
        if (IsValid(Sensor) && Sensor->SessionId == Id)
            return Sensor;
    return nullptr;
}

void AHypermonitorsSubsystem::SampleAll()
{
    for (AHypermonitorsSensor *Sensor : Sensors)
        if (IsValid(Sensor))
            Sensor->Sample(SampleSeconds);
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
    if (Screens.IsEmpty())
        return;
    Sort();
    for (AHypermonitorsScreen *Screen : Screens)
        if (IsValid(Screen))
            Screen->Rebuild();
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
    const TArray<TObjectPtr<AHypermonitorsSensor>> &Sensors = Subsystem->GetSensors();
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
