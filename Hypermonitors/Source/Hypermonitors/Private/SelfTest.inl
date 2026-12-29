// In-game checks, compiled only into scripts/self-test.sh builds (HYPERMONITORS_SELFTEST=1). On a fresh dedicated server with nobody
// on it, 20 s after the world starts: builds belts, a pipe, machines and a small power grid high over the map, feeds them for a few
// minutes and checks what sensors and screens read. Ends with "SELFTEST done: N passed, M failed". Save then and load it: the next
// run finds its sensors, checks what the save kept, and ends the same way. The game must not pause (FG.DSAutoPause False). Never ship it.
#include "Algo/Count.h"
#include "Buildables/FGBuildableConveyorBelt.h"
#include "Buildables/FGBuildableDroneStation.h"
#include "Buildables/FGBuildableGeneratorFuel.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildableDockingStation.h"
#include "Buildables/FGBuildablePowerPole.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "Buildables/FGBuildableResourceSink.h"
#include "Buildables/FGBuildableStorage.h"
#include "FGBlueprintSubsystem.h"
#include "FGBuildableSubsystem.h"
#include "FGDismantleInterface.h"
#include "FGDroneStationInfo.h"
#include "FGDroneVehicle.h"
#include "FGFactoryConnectionComponent.h"
#include "FGGameState.h"
#include "FGInventoryComponent.h"
#include "FGPipeConnectionComponent.h"
#include "FGPipeSubsystem.h"
#include "FGPowerCircuit.h"
#include "FGPowerConnectionComponent.h"
#include "FGPlayerState.h"
#include "FGRecipe.h"
#include "FGRecipeManager.h"
#include "FGSchematicManager.h"
#include "Hypermonitors.h"
#include "HypermonitorsBoard.h"
#include "HypermonitorsHandheld.h"
#include "HypermonitorsHologram.h"
#include "HypermonitorsStyle.h"
#include "Misc/Paths.h"
#include "Resources/FGItemDescriptor.h"
#include <limits>

struct FHypermonitorsSelfTest
{
    AHypermonitorsSubsystem *Mod;
    UWorld *World = Mod->GetWorld();
    const FVector Base = FVector(0., 0., 60000.);
    UClass *Plate = Load<UFGItemDescriptor>(TEXT("Resource/Parts/IronPlate/Desc_IronPlate"));
    UClass *Box = Factory(TEXT("StorageContainerMk1/Build_StorageContainerMk1"));
    int32 Passes = 0, Failures = 0;

    AFGBuildableStorage *SlowSource = nullptr, *FastSource = nullptr, *FastSink = nullptr;
    AFGBuildableConveyorBelt *Fast = nullptr;
    AFGBuildableManufacturer *Smelter = nullptr, *Packager = nullptr, *Unpowered = nullptr;
    AFGBuildableGeneratorFuel *Burner = nullptr, *Coal = nullptr;
    AFGBuildablePowerPole *Pole = nullptr;
    AHypermonitorsSensor *OnSlow = nullptr, *OnFast = nullptr, *OnIngots = nullptr, *OnSmelter = nullptr, *OnPipe = nullptr, *OnTank = nullptr;
    TArray<AFGBuildable *> Machines; // one of each, only to put monitors on
    TArray<AFGBuildable *> Tanks; // Hyperstorage's, if it is installed too
    TArray<AHypermonitorsSensor *> OnTanks;
    static constexpr double InTanks = 123.;
    // Buildings of Teleport Logistics, Hyperspawner and Hyperdepot, where they are installed too: they count what they move.
    TArray<AFGBuildable *> Others; // to put monitors on
    struct FFlowCheck
    {
        AHypermonitorsSensor *On;
        float Want;
        const TCHAR *Title, *Route;
        bool bFluid;
        UClass *Item;
    };
    TArray<FFlowCheck> Flows;
    static constexpr int32 NetworkIcon = 7;
    AFGBuildable *Lit = nullptr; // the personnel teleporter with power
    AHypermonitorsSensor *OnHub = nullptr, *OnTraveller = nullptr, *OnPlainHub = nullptr, *OnPlainTraveller = nullptr; // plain: no icon
    AFGBuildableStorage *Uploader = nullptr;
    // Makes nothing: a jump pad with power, one without; and stations, which hold things.
    TArray<TPair<AHypermonitorsSensor *, EHypermonitorsStatus>> Still; // spawners that don't run, and why
    AHypermonitorsSensor *OnPad = nullptr, *OnDeadPad = nullptr, *OnTrucks = nullptr, *OnFreight = nullptr, *OnFluidFreight = nullptr;
    AHypermonitorsSensor *OnBox = nullptr, *OnBurner = nullptr, *OnPole = nullptr, *OnUnpowered = nullptr;
    float FluidWanted = 0.f;
    TArray<AFGBuildableGeneratorFuel *> SinkBurners;
    AFGBuildableStorage *SinkSource = nullptr;
    AFGBuildable *Sink = nullptr;
    AFGBuildableConveyorBelt *SinkBelt = nullptr;
    AHypermonitorsSensor *OnSink = nullptr;

    // Two of the game's drone ports, 300 m apart; the drone of the first brings the second plates.
    AFGBuildableDroneStation *Sends = nullptr, *Takes = nullptr;
    AHypermonitorsSensor *OnSends = nullptr, *OnTakes = nullptr;
    TArray<float> Left; // when the drone left home, in s
    int32 Aboard = 0;
    bool bWasHome = false, bFlew = false;
    FTimerHandle PortTimer;

    template <class T> static UClass *Load(const TCHAR *Path)
    {
        const FString Name = FPaths::GetBaseFilename(Path);
        return LoadClass<T>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/%s.%s_C"), Path, *Name));
    }
    static UClass *Factory(const TCHAR *Path) { return Load<AFGBuildable>(*(FString(TEXT("Buildable/Factory/")) + Path)); }

    bool Check(bool bPass, const FString &What)
    {
        ++(bPass ? Passes : Failures);
        UE_LOG(LogHypermonitors, Display, TEXT("SELFTEST %s %s"), bPass ? TEXT("pass") : TEXT("FAIL"), *What);
        return bPass;
    }
    void Near(const AHypermonitorsSensor *Sensor, EHypermonitorsKind Kind, float Want, float Within, const TCHAR *What)
    {
        const FHypermonitorsReading &R = Sensor->GetReading();
        Check(R.Kind == Kind && Want > 0.f && FMath::Abs(R.Value - Want) <= Want * Within,
              FString::Printf(TEXT("%s reads %.2f of %.2f, extra %.2f, status %d, item %s; want %.2f within %.0f%%"), What, R.Value, R.Max, R.Extra, int32(R.Status),
                              *GetNameSafe(*R.Item), Want, Within * 100.f));
    }
    void Later(float Seconds, TFunction<void()> Then)
    {
        FTimerHandle Timer;
        Mod->GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(Mod, MoveTemp(Then)), Seconds, false);
    }
    void Finish() { UE_LOG(LogHypermonitors, Display, TEXT("SELFTEST done: %d passed, %d failed"), Passes, Failures); }

    // --- Building ---
    template <class T> T *Build(UClass *Class, const FVector &At, TFunctionRef<void(T *)> Before = [](T *) {})
    {
        const FTransform Where(FRotator::ZeroRotator, At);
        auto *Out = Class ? Cast<T>(AFGBuildableSubsystem::Get(World)->BeginSpawnBuildable(Class, Where)) : nullptr;
        if (!Out)
        {
            UE_LOG(LogHypermonitors, Error, TEXT("SELFTEST could not build %s"), *GetNameSafe(Class));
            return nullptr;
        }
        Before(Out);
        Out->FinishSpawning(Where);
        return Out;
    }
    AHypermonitorsSensor *Sense(AFGBuildable *Target, const FVector &At, EHypermonitorsMount How = EHypermonitorsMount::Stand, UClass *Class = AHypermonitorsSensor::StaticClass())
    {
        return Build<AHypermonitorsSensor>(Class, At, [&](AHypermonitorsSensor *Sensor) { Sensor->Attach(Target, How); });
    }
    static UFGFactoryConnectionComponent *Port(AActor *Of, EFactoryConnectionDirection Way)
    {
        TInlineComponentArray<UFGFactoryConnectionComponent *> Ports(Of);
        for (UFGFactoryConnectionComponent *Each : Ports)
            if (Each->GetDirection() == Way && !Each->IsConnected())
                return Each;
        return nullptr;
    }
    AFGBuildableConveyorBelt *Belt(UClass *Class, AActor *From, AActor *To)
    {
        UFGFactoryConnectionComponent *Out = Port(From, EFactoryConnectionDirection::FCD_OUTPUT), *In = Port(To, EFactoryConnectionDirection::FCD_INPUT);
        if (!Out || !In)
            return nullptr;
        const FVector Along = In->GetComponentLocation() - Out->GetComponentLocation();
        return Build<AFGBuildableConveyorBelt>(Class, Out->GetComponentLocation(), [&](AFGBuildableConveyorBelt *New) {
            *New->GetMutableSplinePointData() = {FSplinePointData(FVector::ZeroVector, Along), FSplinePointData(Along, Along)};
            New->GetConnection0()->SetDirection(EFactoryConnectionDirection::FCD_INPUT);
            New->GetConnection1()->SetDirection(EFactoryConnectionDirection::FCD_OUTPUT);
            New->GetConnection0()->SetConnection(Out);
            New->GetConnection1()->SetConnection(In);
        });
    }
    static FVector Middle(const AFGBuildableConveyorBelt *Of) { return (Of->GetConnection0()->GetComponentLocation() + Of->GetConnection1()->GetComponentLocation()) / 2.; }
    static void Fill(UFGInventoryComponent *Into, UClass *Item, int32 Count)
    {
        if (const int32 Has = Into->GetNumItems(Item); Item && Has < Count)
            Into->AddStack(FInventoryStack(Count - Has, Item), true);
    }
    static bool Join(AActor *A, AActor *To)
    {
        auto *Mine = A ? A->FindComponentByClass<UFGPowerConnectionComponent>() : nullptr;
        auto *Theirs = To ? To->FindComponentByClass<UFGPowerConnectionComponent>() : nullptr;
        if (!Mine || !Theirs)
            return false;
        Mine->SetIsHidden(true);
        Mine->AddHiddenConnection(Theirs);
        return true;
    }
    /** Ingredients in by hand and solid products out by hand, each second; a fluid leaves by its pipe and ingots by their belt. */
    static void Tend(AFGBuildableManufacturer *Machine, bool bEmptySolids)
    {
        if (!IsValid(Machine) || !Machine->GetCurrentRecipe())
            return;
        for (const FItemAmount &Each : UFGRecipe::GetIngredients(Machine, Machine->GetCurrentRecipe()))
            Fill(Machine->GetInputInventory(), Each.ItemClass, 50);
        if (bEmptySolids)
            for (const FItemAmount &Each : UFGRecipe::GetProducts(Machine->GetCurrentRecipe()))
                if (UFGItemDescriptor::GetForm(Each.ItemClass) == EResourceForm::RF_SOLID)
                    if (const int32 Made = Machine->GetOutputInventory()->GetNumItems(Each.ItemClass))
                        Machine->GetOutputInventory()->Remove(Each.ItemClass, Made);
    }
    void Feed()
    {
        if (Uploader) // 10 a second
            Uploader->GetStorageInventory()->AddStack(FInventoryStack(10, Plate), true);
        Tend(Smelter, false);
        Tend(Packager, true);
        for (AFGBuildableGeneratorFuel *Each : SinkBurners)
            if (const auto Fuels = Each->GetDefaultFuelClasses(); Fuels.Num())
                Fill(Each->GetFuelInventory(), Fuels[0].LoadSynchronous(), 50);
        if (Burner)
            if (const auto Fuels = Burner->GetDefaultFuelClasses(); Fuels.Num())
                Fill(Burner->GetFuelInventory(), Fuels[0].LoadSynchronous(), 50);
    }

    AFGBuildablePipeline *Pipe(AActor *From, AActor *To)
    {
        const auto End = [](AActor *Of, EPipeConnectionType Not) -> UFGPipeConnectionComponent * {
            TInlineComponentArray<UFGPipeConnectionComponent *> All(Of);
            for (UFGPipeConnectionComponent *Each : All)
                if (Each->GetPipeConnectionType() != Not)
                    return Each;
            return nullptr;
        };
        UFGPipeConnectionComponent *Out = End(From, EPipeConnectionType::PCT_CONSUMER), *In = End(To, EPipeConnectionType::PCT_PRODUCER);
        if (!Out || !In)
            return nullptr;
        const FVector At = Out->GetComponentLocation(), Along = In->GetComponentLocation() - At;
        auto *New = Build<AFGBuildablePipeline>(Factory(TEXT("Pipeline/Build_Pipeline")), At, [&](AFGBuildablePipeline *Of) {
            *Of->GetMutableSplinePointData() = {FSplinePointData(FVector::ZeroVector, Along), FSplinePointData(Along, Along)};
        });
        if (!New)
            return nullptr;
        Out->SetConnection(New->GetPipeConnection0());
        New->GetPipeConnection1()->SetConnection(In);
        // Joined after they were spawned: one network again.
        AFGPipeSubsystem *Pipes = AFGPipeSubsystem::Get(World);
        Pipes->UnregisterFluidIntegrant(New);
        Pipes->RegisterFluidIntegrant(New);
        return New;
    }

    // --- Other mods' buildings ---
    static bool Installed(const TCHAR *ModName) { return FindObject<UPackage>(nullptr, *FString::Printf(TEXT("/Script/%s"), ModName)) != nullptr; }
    static void Put(UObject *Into, const TCHAR *Name, const FString &Value)
    {
        const FProperty *Property = FindFProperty<FProperty>(Into->GetClass(), Name);
        if (!Property || !Property->ImportText_InContainer(*Value, Into, Into, PPF_None))
            UE_LOG(LogHypermonitors, Error, TEXT("SELFTEST could not set %s of %s"), Name, *GetNameSafe(Into));
    }
    AFGBuildable *Other(const TCHAR *Class, const FVector &At, const TMap<FString, FString> &With = {})
    {
        AFGBuildable *New = Build<AFGBuildable>(FindObject<UClass>(nullptr, *(FString(TEXT("/Script/")) + Class)), At, [&](AFGBuildable *Of) {
            for (const auto &[Name, Value] : With)
                Put(Of, *Name, Value);
        });
        if (New)
            Others.Add(New);
        return New;
    }
    void Watch(AFGBuildable *Of, float Want, const TCHAR *Title, const TCHAR *Route, bool bFluid, UClass *Item)
    {
        if (Check(Of != nullptr, FString::Printf(TEXT("a building for %.0f a minute"), Want)))
            Flows.Add({Sense(Of, Of->GetActorLocation()), Want, Title, Route, bFluid, Item});
    }
    void BuildOthers()
    {
        const auto At = [this](double X, double Y) { return Base + FVector(X, 40000. + Y, 0.); };
        const TCHAR *const NoName = TEXT("");
        UClass *Mk3 = Factory(TEXT("ConveyorBeltMk3/Build_ConveyorBeltMk3")), *Water = Load<UFGItemDescriptor>(TEXT("Resource/RawResources/Water/Desc_Water"));
        auto *Pad = Build<AFGBuildableFactory>(Factory(TEXT("JumpPad/Build_JumpPadAdjustable")), At(0, 24000));
        auto *DeadPad = Build<AFGBuildableFactory>(Factory(TEXT("JumpPad/Build_JumpPadAdjustable")), At(3000, 24000));
        auto *Trucks = Build<AFGBuildableDockingStation>(Factory(TEXT("TruckStation/Build_TruckStation")), At(8000, 24000));
        auto *Freight = Build<AFGBuildableTrainPlatformCargo>(Factory(TEXT("Train/Station/Build_TrainDockingStation")), At(14000, 24000));
        auto *Fluids = Build<AFGBuildableTrainPlatformCargo>(Factory(TEXT("Train/Station/Build_TrainDockingStationLiquid")), At(20000, 24000));
        if (Check(Pad && DeadPad && Trucks && Freight && Fluids && Join(Pad, SinkBurners[0]), TEXT("jump pads, a truck station and freight platforms")))
        {
            OnPad = Sense(Pad, Pad->GetActorLocation());
            OnDeadPad = Sense(DeadPad, DeadPad->GetActorLocation());
            Fill(Trucks->GetInventory(), Plate, 1200);
            Fill(Freight->GetInventory(), Plate, 1200);
            Fill(Fluids->GetInventory(), Water, 600000);
            OnTrucks = Sense(Trucks, Trucks->GetActorLocation());
            OnFreight = Sense(Freight, Freight->GetActorLocation());
            OnFluidFreight = Sense(Fluids, Fluids->GetActorLocation());
        }
        const bool bSpawners = Installed(TEXT("Hyperspawner"));
        const auto Spawner = [&](const TCHAR *Class, const FVector &Where, UClass *Item, const TCHAR *Rate) {
            return Other(Class, Where, {{TEXT("Item"), Item->GetPathName()}, {TEXT("PerMinute"), Rate}});
        };
        if (bSpawners)
        {
            const auto StandsStill = [&](AFGBuildable *Of, EHypermonitorsStatus Why) {
                if (Check(Of != nullptr, TEXT("a spawner that won't run")))
                    Still.Emplace(Sense(Of, Of->GetActorLocation()), Why);
            };
            StandsStill(Spawner(TEXT("Hyperspawner.HyperspawnerBuilding"), At(0, 28000), Plate, TEXT("120")), EHypermonitorsStatus::NotConnected);
            StandsStill(Other(TEXT("Hyperspawner.HyperspawnerBuilding"), At(3000, 28000)), EHypermonitorsStatus::NothingChosen);
            StandsStill(Other(TEXT("Hyperspawner.HyperspawnerItemSink"), At(6000, 28000)), EHypermonitorsStatus::NotConnected);
        }
        if (bSpawners && Installed(TEXT("TeleportLogistics")))
        {
            const FString Plates = FGuid::NewGuid().ToString(), Wet = FGuid::NewGuid().ToString(), HubId = FGuid::NewGuid().ToString();
            UClass *Network = FindObject<UClass>(nullptr, TEXT("/Script/TeleportLogistics.TeleportLogisticsSubsystem"));
            for (TActorIterator<AActor> It(World, Network); It; ++It)
            {
                // The water is on a hub's network, which has an icon; the plates are on the default one, which has none.
                Put(*It, TEXT("Channels"), FString::Printf(TEXT("((Id=%s,Name=\"Pumps\"))"), *HubId));
                Put(*It, TEXT("Routes"), FString::Printf(TEXT("((Id=%s,Name=\"Plates\",Medium=Items),(Id=%s,Channel=%s,Name=\"Water\",Medium=Fluid))"), *Plates, *Wet, *HubId));
            }
            const TCHAR *const PlatesPath = TEXT("Default / Plates"), *const WaterPath = TEXT("Pumps / Water");
            AFGBuildable *Source = Spawner(TEXT("Hyperspawner.HyperspawnerBuilding"), At(0, 0), Plate, TEXT("120"));
            AFGBuildable *In = Other(TEXT("TeleportLogistics.TeleportLogisticsItemInput"), At(3000, 0), {{TEXT("RouteId"), Plates}, {TEXT("Label"), TEXT("Smelter hall")}});
            AFGBuildable *Out = Other(TEXT("TeleportLogistics.TeleportLogisticsItemOutput"), At(6000, 0), {{TEXT("RouteId"), Plates}});
            AFGBuildable *Drain = Other(TEXT("Hyperspawner.HyperspawnerItemSink"), At(9000, 0));
            Check(Source && In && Out && Drain && Belt(Mk3, Source, In) && Belt(Mk3, Out, Drain), TEXT("a spawner, two item teleporters and a sink"));
            Watch(Source, 120.f, NoName, NoName, false, Plate);
            Watch(In, 120.f, TEXT("Smelter hall"), PlatesPath, false, Plate);
            Watch(Out, 120.f, NoName, PlatesPath, false, Plate);
            Watch(Drain, 120.f, NoName, NoName, false, Plate);
            Source = Spawner(TEXT("Hyperspawner.HyperspawnerFluid"), At(0, 4000), Water, TEXT("90"));
            In = Other(TEXT("TeleportLogistics.TeleportLogisticsFluidInput"), At(3000, 4000), {{TEXT("RouteId"), Wet}, {TEXT("Label"), TEXT("Pump house")}});
            Out = Other(TEXT("TeleportLogistics.TeleportLogisticsFluidOutput"), At(6000, 4000), {{TEXT("RouteId"), Wet}});
            Drain = Other(TEXT("Hyperspawner.HyperspawnerFluidSink"), At(9000, 4000));
            Check(Source && In && Out && Drain && Pipe(Source, In) && Pipe(Out, Drain), TEXT("the same for water"));
            Watch(Source, 90.f, NoName, NoName, true, Water);
            Watch(In, 90.f, TEXT("Pump house"), WaterPath, true, Water);
            Watch(Out, 90.f, NoName, WaterPath, true, Water);
            Watch(Drain, 90.f, NoName, NoName, true, Water);
            AFGBuildable *Hub = Other(TEXT("TeleportLogistics.TeleportLogisticsHub"), At(0, 8000), {{TEXT("TeleporterId"), HubId}, {TEXT("NetworkIcon"), FString::Printf(TEXT("(IconID=%d)"), NetworkIcon)}});
            AFGBuildable *Traveller = Other(TEXT("TeleportLogistics.TeleportLogisticsTravelHub"), At(5000, 8000), {{TEXT("HubName"), TEXT("Base camp")}, {TEXT("HubChannel"), HubId}});
            if (Check(Hub && Traveller, TEXT("a hub and a personnel teleporter")))
            {
                OnHub = Sense(Hub, Hub->GetActorLocation());
                OnTraveller = Sense(Traveller, Traveller->GetActorLocation());
                // Alone on its own burners' grid, as it takes 50 MW.
                TArray<AFGBuildableGeneratorFuel *> Own;
                for (int32 Index = 0; Index < 2; ++Index)
                    if (auto *Each = Build<AFGBuildableGeneratorFuel>(Factory(TEXT("GeneratorBiomass/Build_GeneratorBiomass_Automated")), At(5000. + 2000. * Index, 11000)))
                        Own.Add(Each);
                if (Own.Num() == 2 && Join(Traveller, Own[0]) && Join(Traveller, Own[1]))
                {
                    SinkBurners.Append(Own); // fed with them
                    Lit = Traveller;
                }
                Check(Lit != nullptr, TEXT("power for it"));
            }
            const FString PlainId = FGuid::NewGuid().ToString();
            Hub = Other(TEXT("TeleportLogistics.TeleportLogisticsHub"), At(10000, 8000), {{TEXT("TeleporterId"), PlainId}});
            Traveller = Other(TEXT("TeleportLogistics.TeleportLogisticsTravelHub"), At(15000, 8000), {{TEXT("HubChannel"), PlainId}});
            if (Check(Hub && Traveller, TEXT("the same without names or an icon")))
            {
                OnPlainHub = Sense(Hub, Hub->GetActorLocation());
                OnPlainTraveller = Sense(Traveller, Traveller->GetActorLocation());
            }
        }
        if (bSpawners && Installed(TEXT("Hyperdepot")))
        {
            // Slow, as a new depot is full at one stack. 30 a minute in, for under two minutes.
            const auto Depot = [](const TCHAR *Name) { return LoadClass<AFGBuildable>(nullptr, *FString::Printf(TEXT("/Hyperdepot/%s.%s_C"), Name, Name)); };
            AFGBuildable *Source = Spawner(TEXT("Hyperspawner.HyperspawnerBuilding"), At(0, 14000), Load<UFGItemDescriptor>(TEXT("Resource/Parts/IronRod/Desc_IronRod")), TEXT("30"));
            auto *DepotPort = Build<AFGBuildable>(Depot(TEXT("Build_HyperdepotPort")), At(3000, 14000));
            Check(Source && DepotPort && Belt(Mk3, Source, DepotPort), TEXT("a spawner and a depot port"));
            Watch(DepotPort, 30.f, NoName, NoName, false, Load<UFGItemDescriptor>(TEXT("Resource/Parts/IronRod/Desc_IronRod")));
            Uploader = Build<AFGBuildableStorage>(Depot(TEXT("Build_HyperdepotUploader")), At(3000, 18000));
            Watch(Uploader, 600.f, NoName, NoName, false, Plate);
        }
    }
    void Says(const AHypermonitorsSensor *On, const TCHAR *Want, EHypermonitorsKind Kind)
    {
        const FHypermonitorsReading &R = On->GetReading();
        const FString Value = HypermonitorsText::Value(R).ToString();
        Check(R.Kind == Kind && Value.Equals(Want), FString::Printf(TEXT("%s says \"%s\" (want \"%s\"), of \"%s\", \"%s\""), *GetNameSafe(On->GetTarget()), *Value, Want,
                                                                    *HypermonitorsText::Name(FString(), R).ToString(), *HypermonitorsText::Detail(R).ToString()));
    }
    void OthersRead()
    {
        for (const auto &[On, Why] : Still)
        {
            const FHypermonitorsReading &R = On->GetReading();
            const FString Title = HypermonitorsText::Title(FString(), R).ToString();
            Check(R.Status == Why && !Title.IsEmpty() && !Title.Contains(TEXT("Hyper")) && HypermonitorsText::Title(TEXT("Mine"), R).ToString().Equals(TEXT("Mine")) &&
                      HypermonitorsText::Subject(TEXT("Mine"), R).ToString().StartsWith(Title),
                  FString::Printf(TEXT("\"%s\", \"%s\", stands still: \"%s\" (status %d, want %d)"), *Title, *HypermonitorsText::Subject(FString(), R).ToString(), *HypermonitorsText::Summary(R).ToString(), int32(R.Status), int32(Why)));
        }
        if (OnFluidFreight)
        {
            Check(AHypermonitorsSensor::SteadyRate(240140.f, 0.f) == 240000.f && AHypermonitorsSensor::SteadyRate(238100.f, 240000.f) == 240000.f && AHypermonitorsSensor::SteadyRate(120.f, 780.f) == 120.f &&
                      AHypermonitorsSensor::SteadyRate(1875.4f, 0.f) == 1875.f && AHypermonitorsSensor::SteadyRate(3.5f, 0.f) == 3.5f, TEXT("steady rates"));
            Says(OnPad, TEXT("Ready"), EHypermonitorsKind::Consumer);
            Says(OnDeadPad, TEXT("No power"), EHypermonitorsKind::Consumer);
            const FHypermonitorsReading &R = OnPad->GetReading();
            const TArray<FHypermonitorsReading> More = OnPad->Others();
            Check(R.Value > 0.f && R.Share() < 0.f && More.Num() == 1 && More[0].Metric == EHypermonitorsMetric::Power && FMath::IsNearlyEqual(More[0].Value, R.Value),
                  FString::Printf(TEXT("a jump pad's power is a choice: \"%s\" %.1f of %.1f"), More.Num() ? *HypermonitorsText::Value(More[0]).ToString() : TEXT(""), R.Value, R.Max));
            const FHypermonitorsRow Row = OnPad->ToRow();
            const TArray<FHypermonitorsRow> Sum = HypermonitorsText::Totals({Row, Row});
            Check(Sum.Num() == 1 && FMath::IsNearlyEqual(Sum[0].Reading.Value, 2.f * R.Value) && !HypermonitorsText::Value(Sum[0].Reading).ToString().IsEmpty(), TEXT("and still adds up"));
            Near(OnTrucks, EHypermonitorsKind::Storage, 1200.f, .001f, TEXT("a truck station"));
            Near(OnFreight, EHypermonitorsKind::Storage, 1200.f, .001f, TEXT("a freight platform"));
            Near(OnFluidFreight, EHypermonitorsKind::Tank, 600.f, .001f, TEXT("a fluid freight platform"));
            for (const AHypermonitorsSensor *Each : {OnTrucks, OnFreight, OnFluidFreight})
                Check(Each->GetReading().Max >= Each->GetReading().Value, FString::Printf(TEXT("%s says \"%s\", of \"%s\", \"%s\""), *GetNameSafe(Each->GetTarget()), *HypermonitorsText::Value(Each->GetReading()).ToString(),
                                                                                     *HypermonitorsText::Name(FString(), Each->GetReading()).ToString(), *HypermonitorsText::Detail(Each->GetReading()).ToString()));
        }
        for (const FFlowCheck &Each : Flows)
        {
            const FHypermonitorsReading &R = Each.On->GetReading();
            const FString Name = Each.On->GetTarget() ? Each.On->GetTarget()->GetClass()->GetName() : TEXT("?");
            Near(Each.On, EHypermonitorsKind::Flow, Each.Want, .07f, *Name);
            Check(R.IsFluid() == Each.bFluid && *R.Item == Each.Item && !R.bMixed && R.Status == EHypermonitorsStatus::Running && R.Title.Equals(Each.Title) && R.Route.ToString().Equals(Each.Route),
                  FString::Printf(TEXT("%s: \"%s\" on \"%s\", of %s%s, \"%s\", \"%s\", \"%s\""), *Name, *R.Title, *R.Route.ToString(), *GetNameSafe(*R.Item), R.IsFluid() ? TEXT(", a fluid") : TEXT(""),
                                  *HypermonitorsText::Name(FString(), R).ToString(), *HypermonitorsText::Value(R).ToString(), *HypermonitorsText::Detail(R).ToString()));
        }
        for (const FFlowCheck &Each : Flows)
        {
            const int32 Want = FString(Each.Route).StartsWith(TEXT("Pumps")) ? NetworkIcon : INDEX_NONE, Got = Each.On->GetReading().Icon.IconID;
            Check(Got == Want, FString::Printf(TEXT("%s has icon %d (want %d)"), *GetNameSafe(Each.On->GetTarget()), Got, Want));
        }
        if (OnPlainHub && OnPlainTraveller)
        {
            // A hub nobody named is "Hub 1A2B3C4D"; a personnel teleporter's own such name is left out.
            const FHypermonitorsReading &Hub = OnPlainHub->GetReading(), &Traveller = OnPlainTraveller->GetReading();
            Check(Hub.Title.StartsWith(TEXT("Hub ")) && Traveller.Title.IsEmpty() && Traveller.Route.ToString().Equals(Hub.Title) && Hub.Icon.IconID == INDEX_NONE && Traveller.Icon.IconID == INDEX_NONE,
                  FString::Printf(TEXT("without names or an icon: \"%s\", \"%s\" on \"%s\", icons %d and %d"), *Hub.Title, *Traveller.Title, *Traveller.Route.ToString(), Hub.Icon.IconID, Traveller.Icon.IconID));
        }
        if (OnHub && OnTraveller)
        {
            Check(OnHub->GetReading().Icon.IconID == NetworkIcon && OnTraveller->GetReading().Icon.IconID == NetworkIcon,
                  FString::Printf(TEXT("a hub has icon %d, its personnel teleporter %d (want %d)"), OnHub->GetReading().Icon.IconID, OnTraveller->GetReading().Icon.IconID, NetworkIcon));
            Says(OnHub, TEXT("No power"), EHypermonitorsKind::Consumer);
            Says(OnTraveller, OnTraveller->GetTarget() == Lit ? TEXT("Ready") : TEXT("No power"), EHypermonitorsKind::Consumer);
            const FHypermonitorsReading &Hub = OnHub->GetReading(), &Traveller = OnTraveller->GetReading();
            Check(Hub.Kind == EHypermonitorsKind::Consumer && Hub.Title.Equals(TEXT("Pumps")) && Traveller.Kind == EHypermonitorsKind::Consumer && Traveller.Title.Equals(TEXT("Base camp")) &&
                      Traveller.Route.ToString().Equals(Hub.Title),
                  FString::Printf(TEXT("a hub \"%s\", and \"%s\" on \"%s\""), *Hub.Title, *Traveller.Title, *Traveller.Route.ToString()));
        }
        if (Flows.Num())
        {
            AFGBuildable *Running = Flows[0].On->GetTarget();
            AHypermonitorsSensor *New = Sense(Running, Running->GetActorLocation());
            New->Sample(.01f);
            Check(New->GetReading().Kind == EHypermonitorsKind::Flow && New->GetReading().Status == EHypermonitorsStatus::None, FString::Printf(TEXT("a new monitor blames nothing yet (status %d)"), int32(New->GetReading().Status)));
        }
        for (const FFlowCheck &Each : Flows)
            if (Each.On->GetReading().Extra >= 0.f)
            {
                FHypermonitorsSensorSettings Set = Each.On->GetSettings();
                Set.Metric = EHypermonitorsMetric::Stock;
                Each.On->Configure(Set);
                Each.On->Sample(.01f);
                const FHypermonitorsReading &R = Each.On->GetReading();
                Check(R.Metric == EHypermonitorsMetric::Stock && R.Max > 0.f && R.Value >= 0.f && R.Value <= R.Max, FString::Printf(TEXT("its contents: \"%s\""), *HypermonitorsText::Value(R).ToString()));
            }
    }
    /** Rates from a running total alone, by hand: steady, a trickle, bursts, and after each a stop. */
    void Rates()
    {
        AHypermonitorsSensor *Sensor = Lister[0];
        const auto Run = [Sensor](const TCHAR *What, float PerMinute, float Every, float Within, FHypermonitorsSelfTest &Test) {
            Sensor->Flowed.Reset();
            Sensor->SmoothedFlow = -1.f;
            double Total = 0.;
            float Low = MAX_flt, High = 0.f, Rate = 0.f;
            for (int32 Step = 1; Step <= 400; ++Step) // 200 s
            {
                Total = FMath::FloorToDouble(Step * .5 / Every) * PerMinute * Every / 60.;
                Rate = Sensor->FlowRate(Total, false, .5f);
                if (Step > 200)
                {
                    Low = FMath::Min(Low, Rate);
                    High = FMath::Max(High, Rate);
                }
            }
            for (int32 Step = 0; Step < 140; ++Step)
                Rate = Sensor->FlowRate(Total, false, .5f);
            Test.Check(Low >= PerMinute * (1.f - Within) && High <= PerMinute * (1.f + Within) && Rate == 0.f,
                       FString::Printf(TEXT("%s: %.1f to %.1f of %.1f a minute, then %.1f"), What, Low, High, PerMinute, Rate));
        };
        Run(TEXT("steady"), 780.f, .5f, .02f, *this);
        Run(TEXT("Flux"), 240000.f, .5f, .02f, *this);
        Run(TEXT("a trickle"), 6.f, 10.f, .2f, *this);
        Run(TEXT("bursts"), 300.f, 20.f, .35f, *this);
        Sensor->Flowed.Reset();
        Sensor->SmoothedFlow = -1.f;
    }

    bool BuildAll()
    {
        const auto At = [this](double X, double Y) { return Base + FVector(X, Y, 0.); };
        // Containers keep their belts full, so these run at belt speed: 60 and 270 a minute.
        SlowSource = Build<AFGBuildableStorage>(Box, At(0, 0));
        FastSource = Build<AFGBuildableStorage>(Box, At(0, 3000));
        auto *SlowSink = Build<AFGBuildableStorage>(Box, At(3000, 0));
        FastSink = Build<AFGBuildableStorage>(Box, At(3000, 3000));
        // 30 ingots a minute, on power of its own.
        Smelter = Build<AFGBuildableManufacturer>(Factory(TEXT("SmelterMk1/Build_SmelterMk1")), At(0, 6000));
        auto *IngotSink = Build<AFGBuildableStorage>(Box, At(3000, 6000));
        // A packager that unpacks makes a fluid from items: into a pipe and a tank.
        Packager = Build<AFGBuildableManufacturer>(Factory(TEXT("Packager/Build_Packager")), At(0, 9000));
        auto *Tank = Build<AFGBuildableFactory>(Factory(TEXT("IndustrialFluidContainer/Build_IndustrialTank")), At(2500, 9000));
        Unpowered = Build<AFGBuildableManufacturer>(Factory(TEXT("ConstructorMk1/Build_ConstructorMk1")), At(0, 12000));
        Burner = Build<AFGBuildableGeneratorFuel>(Factory(TEXT("GeneratorBiomass/Build_GeneratorBiomass_Automated")), At(0, 15000));
        Pole = Build<AFGBuildablePowerPole>(Factory(TEXT("PowerPoleMk1/Build_PowerPoleMk1")), At(3000, 15000));
        if (!SlowSource || !FastSource || !SlowSink || !FastSink || !Smelter || !IngotSink || !Packager || !Tank || !Unpowered || !Burner || !Pole)
            return Check(false, TEXT("buildings"));
        // On no grid, so it burns nothing: coal, and its water beside it.
        Coal = Build<AFGBuildableGeneratorFuel>(Factory(TEXT("GeneratorCoal/Build_GeneratorCoal")), At(-10000, 6000));
        if (Coal)
        {
            Coal->GetFuelInventory()->AddStackToIndex(Coal->GetFuelInventoryIndex(), FInventoryStack(60, Coal->GetDefaultFuelClasses()[0].LoadSynchronous()), true);
            Coal->GetFuelInventory()->AddStackToIndex(Coal->GetSupplementalResourceInventoryIndex(), FInventoryStack(20000, Coal->GetSupplementalResourceClass()), true);
        }
        Fill(SlowSource->GetStorageInventory(), Plate, 4800);
        Fill(FastSource->GetStorageInventory(), Plate, 4800);
        Smelter->SetRecipe(Load<UFGRecipe>(TEXT("Recipes/Smelter/Recipe_IngotIron")));
        Packager->SetRecipe(Load<UFGRecipe>(TEXT("Recipes/Packager/Recipe_UnpackageSulfuricAcid")));
        Unpowered->SetRecipe(Load<UFGRecipe>(TEXT("Recipes/Constructor/Recipe_IronPlate")));

        UClass *Mk1 = Factory(TEXT("ConveyorBeltMk1/Build_ConveyorBeltMk1")), *Mk3 = Factory(TEXT("ConveyorBeltMk3/Build_ConveyorBeltMk3"));
        AFGBuildableConveyorBelt *Slow = Belt(Mk1, SlowSource, SlowSink), *Ingots = Belt(Mk1, Smelter, IngotSink);
        Fast = Belt(Mk3, FastSource, FastSink);

        AFGBuildablePipeline *Line = Pipe(Packager, Tank);
        if (!Check(Slow && Ingots && Fast && Line, TEXT("belts and a pipe built")))
            return false;

        for (const TCHAR *Path :
             {TEXT("SmelterMk1/Build_SmelterMk1"), TEXT("ConstructorMk1/Build_ConstructorMk1"), TEXT("AssemblerMk1/Build_AssemblerMk1"), TEXT("FoundryMk1/Build_FoundryMk1"),
              TEXT("ManufacturerMk1/Build_ManufacturerMk1"), TEXT("OilRefinery/Build_OilRefinery"), TEXT("Packager/Build_Packager"), TEXT("Blender/Build_Blender"),
              TEXT("HadronCollider/Build_HadronCollider"), TEXT("Converter/Build_Converter"), TEXT("QuantumEncoder/Build_QuantumEncoder"), TEXT("GeneratorCoal/Build_GeneratorCoal"),
              TEXT("GeneratorFuel/Build_GeneratorFuel"), TEXT("GeneratorNuclear/Build_GeneratorNuclear"), TEXT("StorageContainerMk1/Build_StorageContainerMk1"),
              TEXT("StorageContainerMk2/Build_StorageContainerMk2"), TEXT("PowerStorage/Build_PowerStorageMk1"), TEXT("ResourceSink/Build_ResourceSink"),
              TEXT("IndustrialFluidContainer/Build_IndustrialTank"), TEXT("MinerMk1/Build_MinerMk1"), TEXT("MinerMk2/Build_MinerMk2"), TEXT("OilPump/Build_OilPump"),
              TEXT("WaterPump/Build_WaterPump")})
            if (AFGBuildable *Machine = Build<AFGBuildable>(Factory(Path), At(30000., 8000. * Machines.Num())))
                Machines.Add(Machine);
        if (FindObject<UPackage>(nullptr, TEXT("/Script/Hyperstorage")))
            for (const TCHAR *Name : {TEXT("Small"), TEXT("Large"), TEXT("Silo"), TEXT("Multi"), TEXT("Oil"), TEXT("Fuel"), TEXT("Water"), TEXT("Gas")})
                if (AFGBuildable *Each = Build<AFGBuildable>(FindObject<UClass>(nullptr, *FString::Printf(TEXT("/Script/Hyperstorage.HyperstorageTank%s"), Name)), At(45000., 8000. * Tanks.Num())))
                {
                    if (const auto *Stored = FindFProperty<FArrayProperty>(Each->GetClass(), TEXT("Stored")))
                        if (auto &Rooms = *Stored->ContainerPtrToValuePtr<TArray<double>>(Each); Rooms.Num())
                            Rooms[0] = InTanks;
                    Tanks.Add(Each);
                    OnTanks.Add(Sense(Each, Each->GetActorLocation()));
                }

        World->GetGameState<AFGGameState>()->SetCheatNoPower(false);
        Check(Join(Smelter, Burner) && Join(Packager, Burner) && Join(Pole, Burner), TEXT("a grid of a burner, two machines and a pole"));

        // A sink on a Mk.3 belt, with power of its own.
        SinkSource = Build<AFGBuildableStorage>(Box, At(0, 18000));
        Sink = Build<AFGBuildable>(Factory(TEXT("ResourceSink/Build_ResourceSink")), At(4000, 18000));
        for (int32 Index = 0; Index < 2; ++Index)
            if (auto *Each = Build<AFGBuildableGeneratorFuel>(Factory(TEXT("GeneratorBiomass/Build_GeneratorBiomass_Automated")), At(8000, 18000 + 2000 * Index)))
            {
                SinkBurners.Add(Each);
                Join(Sink, Each);
            }
        if (!Check(SinkSource && Sink && SinkBurners.Num() == 2, TEXT("a sink")))
            return false;
        Fill(SinkSource->GetStorageInventory(), Plate, 4800);
        SinkBelt = Belt(Mk3, SinkSource, Sink);
        OnSink = Sense(Sink, Sink->GetActorLocation() + FVector(0., 0., 900.));

        OnSlow = Sense(Slow, Middle(Slow), EHypermonitorsMount::Belt, AHypermonitorsMonitor::StaticClass());
        OnFast = Sense(Fast, Middle(Fast) + FVector(0., 95., 10.), EHypermonitorsMount::Belt);
        OnIngots = Sense(Ingots, Middle(Ingots), EHypermonitorsMount::Belt);
        OnSmelter = Sense(Smelter, Smelter->GetActorLocation() + FVector(0., 0., 200.));
        OnPipe = Sense(Line, Line->GetActorLocation() + FVector(0., 0., 78.), EHypermonitorsMount::Pipe);
        OnTank = Sense(Tank, Tank->GetActorLocation());
        OnBox = Sense(FastSink, FastSink->GetActorLocation() + FVector(0., 0., 200.));
        OnBurner = Sense(Burner, Burner->GetActorLocation());
        OnPole = Sense(Pole, Pole->GetActorLocation());
        OnUnpowered = Sense(Unpowered, Unpowered->GetActorLocation());
        for (const FItemAmount &Each : UFGRecipe::GetProducts(Packager->GetCurrentRecipe()))
            if (UFGItemDescriptor::GetForm(Each.ItemClass) != EResourceForm::RF_SOLID)
                FluidWanted = Each.Amount * 0.06f / Packager->GetProductionCycleTime();
        Feed();
        FTimerHandle Feeding;
        Mod->GetWorldTimerManager().SetTimer(Feeding, FTimerDelegate::CreateWeakLambda(Mod, [this] { Feed(); }), 1.f, true);
        return true;
    }

    // --- Checks ---
    void Texts()
    {
        FHypermonitorsSensorSettings Typed;
        Typed.Name = TEXT("  Iron\n plates\t ");
        Typed.Network = FString::ChrN(60, TEXT('n'));
        Typed.AlarmBelow = std::numeric_limits<float>::quiet_NaN();
        Typed.AlarmAbove = -5.f;
        Typed.Clean();
        Check(Typed.Name.Equals(TEXT("Iron plates")) && Typed.Network.Len() == FHypermonitorsSensorSettings::MaxNetwork && Typed.AlarmBelow == -1.f && Typed.AlarmAbove == -1.f,
              FString::Printf(TEXT("cleaned: \"%s\", a network of %d, alarms %.1f and %.1f"), *Typed.Name, Typed.Network.Len(), Typed.AlarmBelow, Typed.AlarmAbove));
        Typed.Name = FString::ChrN(FHypermonitorsSensorSettings::MaxName - 1, TEXT('a')) + TEXT("\xD83D\xDE00");
        Typed.Clean();
        Check(Typed.Name.Len() == FHypermonitorsSensorSettings::MaxName - 1, TEXT("a name is not cut in the middle of an emoji"));

        const TPair<const TCHAR *, float> Amounts[] = {{TEXT("1,200"), 1200.f}, {TEXT("1 200"), 1200.f}, {TEXT("0.5"), 0.5f}, {TEXT("0,5"), 0.5f}, {TEXT("0"), 0.f}, {TEXT(""), -1.f}};
        for (const auto &[Text, Want] : Amounts)
        {
            float Got = -2.f;
            Check(HypermonitorsUi::ParseAmount(Text, Got) && FMath::IsNearlyEqual(Got, Want), FString::Printf(TEXT("typed \"%s\" is %.2f (want %.2f)"), Text, Got, Want));
        }
        float Unused = 0.f;
        Check(!HypermonitorsUi::ParseAmount(TEXT("12a"), Unused) && !HypermonitorsUi::ParseAmount(TEXT("."), Unused), TEXT("typed \"12a\" and \".\" are refused"));
    }

    void Alarms()
    {
        // By hand, so nothing else samples in between: the box holds 100.
        AHypermonitorsSensor *Sensor = Lister[0];
        FHypermonitorsSensorSettings Set = Sensor->GetSettings();
        const auto Next = [Sensor] {
            Sensor->Sample(0.5f);
            return Sensor->GetReading().Alarm;
        };
        Sensor->Age = 0.f;
        Set.AlarmBelow = 500.f;
        Sensor->Configure(Set);
        Next(), Next();
        Check(Next() == EHypermonitorsAlarm::None, TEXT("no alarm in the first seconds"));
        Sensor->Age = 100.f;
        const EHypermonitorsAlarm First = Next(), Second = Next();
        Check(First == EHypermonitorsAlarm::None && Second == EHypermonitorsAlarm::Low, FString::Printf(TEXT("low alarm on the second sample (%d, %d)"), int32(First), int32(Second)));
        Set.AlarmBelow = -1.f;
        Set.AlarmAbove = 50.f;
        Sensor->Configure(Set);
        Next();
        Check(Next() == EHypermonitorsAlarm::High, TEXT("high alarm"));
        Set.AlarmAbove = -1.f;
        Sensor->Configure(Set);
        const EHypermonitorsAlarm Still = Next(), Over = Next();
        Check(Still == EHypermonitorsAlarm::High && Over == EHypermonitorsAlarm::None, FString::Printf(TEXT("alarm off on the second sample (%d, %d)"), int32(Still), int32(Over)));
    }

    AHypermonitorsSensor *Lister[3] = {};
    AHypermonitorsScreen *Screen = nullptr;
    FString Listed() const
    {
        TArray<FString> Names;
        for (const FHypermonitorsRow &Row : Screen->GetRows())
            Names.Add(Row.Name);
        return FString::Join(Names, TEXT(" "));
    }
    void Shows(const FHypermonitorsScreenSettings &Settings, const TArray<int32> &Picked, const TCHAR *Want, const TCHAR *What)
    {
        Mod->Sort();
        Screen->Configure(Settings, Picked);
        Check(Listed().Equals(Want), FString::Printf(TEXT("%s: \"%s\" (want \"%s\")"), What, *Listed(), Want));
    }
    void Screens()
    {
        const TCHAR *const Names[] = {TEXT("Bravo"), TEXT("Alfa"), TEXT("Charlie")}, *const Networks[] = {TEXT("Alpha"), TEXT(" alpha"), TEXT("Beta")};
        const int32 Counts[] = {100, 2000, 300};
        for (int32 Index = 0; Index < 3; ++Index)
        {
            auto *Holds = Build<AFGBuildableStorage>(Box, Base + FVector(-5000., 3000. * Index, 0.));
            Fill(Holds->GetStorageInventory(), Plate, Counts[Index]);
            Lister[Index] = Sense(Holds, Holds->GetActorLocation() + FVector(0., 0., 200.));
            FHypermonitorsSensorSettings Set;
            Set.Name = Names[Index];
            Set.Network = Networks[Index];
            Lister[Index]->Configure(Set);
            Lister[Index]->Sample(0.5f);
        }
        const FHypermonitorsReading &Read = Lister[1]->GetReading();
        Check(Read.Kind == EHypermonitorsKind::Storage && Read.Value == 2000.f && Read.Max == 24.f * UFGItemDescriptor::GetStackSize(Plate) && *Read.Item == Plate && !Read.bMixed,
              FString::Printf(TEXT("a container of 2,000 plates reads %.0f of %.0f %s"), Read.Value, Read.Max, *GetNameSafe(*Read.Item)));
        Alarms();

        Screen = Build<AHypermonitorsScreen>(AHypermonitorsScreen::StaticClass(), Base + FVector(-8000., 0., 0.), [](AHypermonitorsScreen *New) { New->SetStanding(true); });
        FHypermonitorsScreenSettings Set;
        Set.Network = TEXT("ALPHA ");
        Shows(Set, {}, TEXT("Alfa Bravo"), TEXT("a network, by name, whatever its case"));
        FHypermonitorsSensorSettings Alarmed = Lister[0]->GetSettings();
        Alarmed.AlarmBelow = 500.f;
        Lister[0]->Configure(Alarmed);
        Lister[0]->Age = 100.f;
        Lister[0]->Sample(0.5f);
        Lister[0]->Sample(0.5f);
        Shows(Set, {}, TEXT("Bravo Alfa"), TEXT("alarms first"));
        Set.bAlarmsFirst = false;
        Shows(Set, {}, TEXT("Alfa Bravo"), TEXT("alarms in their place"));
        Shows(Set, {Lister[2]->SessionId, 999999, Lister[0]->SessionId, Lister[2]->SessionId}, TEXT("Charlie Bravo"), TEXT("picked, in that order, once each"));
        Check(Screen->GetPicked() == TArray<int32>({Lister[2]->SessionId, Lister[0]->SessionId}), TEXT("the window is told what is picked"));

        TArray<FHypermonitorsRow> Rows;
        for (const AHypermonitorsSensor *Each : Lister)
            Rows.Add(Each->ToRow());
        Rows.Add(OnPole->ToRow());
        const TArray<FHypermonitorsRow> Totals = HypermonitorsText::Totals(Rows);
        Check(Totals.Num() == 1 && Totals[0].Reading.Value == 2400.f && *Totals[0].Reading.Item == Plate,
              FString::Printf(TEXT("totals: %d lines, the first %.0f (want 1 of 2,400)"), Totals.Num(), Totals.Num() ? Totals[0].Reading.Value : 0.f));

        FHypermonitorsRow Empty = Rows[0], Made = Rows[0];
        Empty.Reading.Item = nullptr;
        Made.Reading.Kind = EHypermonitorsKind::Machine;
        const TArray<FHypermonitorsRow> Mixed = HypermonitorsText::Totals({Empty, Empty, Made, Made});
        Check(Mixed.Num() == 1 && Mixed[0].Name.EndsWith(TEXT(" made")), FString::Printf(TEXT("totals leave out empty ones and name what is made (%d, \"%s\")"), Mixed.Num(), Mixed.Num() ? *Mixed[0].Name : TEXT("")));
        FHypermonitorsSensorSettings Recased = Lister[0]->GetSettings();
        const FString Before = Recased.Name;
        Recased.Name = Before.ToUpper();
        Lister[0]->Configure(Recased);
        Check(Lister[0]->GetSettings().Name != Before && Lister[0]->GetSettings().Name.TrimEnd().Equals(TEXT("BRAVO")), TEXT("a name in other capitals replicates"));
        Recased.Name = Before;
        Lister[0]->Configure(Recased);

        Pages();
        Sorts();
        BoardRules();
        Boards();
        Unlocks();

        // A Blueprint of it: the copies belong together, not to the originals.
        Blueprint();
    }
    FHypermonitorsTile Tile(EHypermonitorsTile Kind, int32 X, int32 Y, int32 W, int32 H, int32 Id = 0, const TCHAR *Text = TEXT(""))
    {
        FHypermonitorsTile Out;
        Out.Kind = Kind;
        HypermonitorsBoard::Set(Out, FIntRect(X, Y, X + W, Y + H));
        Out.Id = Id;
        Out.Text = Text;
        return Out;
    }
    /** Bravo holds 100 plates, Alfa 2,000, Charlie 300, in the same containers. */
    void Sorts()
    {
        using enum EHypermonitorsSort;
        const TArray<int32> All = {Lister[2]->SessionId, Lister[0]->SessionId, Lister[1]->SessionId};
        FHypermonitorsScreenSettings Set;
        Set.bAlarmsFirst = false;
        const auto Is = [&](EHypermonitorsSort By, const TCHAR *Want, const TCHAR *What) {
            Set.Sort = By;
            Shows(Set, All, Want, What);
        };
        Is(Name, TEXT("Charlie Bravo Alfa"), TEXT("sorted as picked"));
        Is(Highest, TEXT("Alfa Charlie Bravo"), TEXT("highest first"));
        Is(Lowest, TEXT("Bravo Charlie Alfa"), TEXT("lowest first"));
        Is(Fullest, TEXT("Alfa Charlie Bravo"), TEXT("fullest first"));
        const float Was = Lister[0]->Reading.Value;
        Lister[0]->Reading.Value = 1e6f;
        Screen->Rebuild();
        Check(Listed().Equals(TEXT("Alfa Charlie Bravo")), TEXT("rows keep their places for a while"));
        Screen->SortedAt = -AHypermonitorsScreen::SortSeconds;
        Screen->Rebuild();
        Check(Listed().Equals(TEXT("Bravo Alfa Charlie")), FString::Printf(TEXT("then they are sorted again (\"%s\")"), *Listed()));
        Lister[0]->Reading.Value = Was;
        Is(Emptiest, TEXT("Bravo Charlie Alfa"), TEXT("emptiest first"));
        Set.bAlarmsFirst = true; // Bravo's is on
        Is(Highest, TEXT("Bravo Alfa Charlie"), TEXT("alarms first, then highest"));
    }
    /** Tiles never overlap or leave the grid, whatever a client sends. */
    void BoardRules()
    {
        using enum EHypermonitorsTile;
        namespace Rules = HypermonitorsBoard;
        const FIntPoint Grid(4, 3);
        FHypermonitorsReading Lots;
        Lots.Kind = EHypermonitorsKind::Storage, Lots.Value = 17250000.f, Lots.Max = 20000000.f;
        const FString Short = HypermonitorsText::Value(Lots).ToString();
        Check(Short.Len() <= 12 && Short.EndsWith(TEXT("20M")), FString::Printf(TEXT("millions stay short in a row: \"%s\""), *Short));
        const auto Sound = [](const TArray<FHypermonitorsTile> &Tiles, const FIntPoint &On) {
            for (int32 Index = 0; Index < Tiles.Num(); ++Index)
                if (!Rules::IsFree(Tiles, On, Rules::Place(Tiles[Index]), Index))
                    return false;
            return true;
        };
        TArray<FHypermonitorsTile> Sent = {Tile(Sensor, 0, 0, 2, 1, 1), Tile(Sensor, 1, 0, 2, 1, 2), Tile(Sensor, 2, 0, 2, 1, 1), Tile(Heading, 3, 2, 2, 1), Tile(Heading, -1, 0, 1, 1), Tile(Heading, 0, 1, MAX_int32, 1),
                                           Tile(Heading, MAX_int32 - 1, 1, 1, 1), Tile(Heading, 0, 2, 0, 1), Tile(EHypermonitorsTile(99), 2, 1, 1, 1), Tile(Sensor, 0, 1, 2, 2, 3)};
        Rules::Clean(Sent, Grid);
        Check(Sent.Num() == 3 && Sent[0].Id == 1 && Sent[1].Kind == Heading && Sent[2].Id == 3 && Sound(Sent, Grid), FString::Printf(TEXT("of 10 tiles the 3 that fit are kept (%d)"), Sent.Num()));

        TArray<FHypermonitorsTile> Tiles;
        int32 Added = 0;
        while (Added < 50 && Rules::Add(Tiles, Grid, Tile(Sensor, 0, 0, 1, 1, 100 + Added)))
            ++Added;
        Check(Added == 6 && Sound(Tiles, Grid), FString::Printf(TEXT("6 sensors fill a small board (%d)"), Added));
        Check(Rules::Put(Tiles, Grid, 0, FIntRect(2, 0, 4, 1)) && Tiles[1].X == 0 && Tiles[0].X == 2 && Sound(Tiles, Grid), TEXT("dropped on another, two tiles trade places"));
        Check(!Rules::Put(Tiles, Grid, 0, FIntRect(2, 0, 4, 2)) && !Rules::Put(Tiles, Grid, 0, FIntRect(3, 0, 5, 1)) && Sound(Tiles, Grid), TEXT("no growing over another, or off the board"));

        // Any number of sensors, on any board: sound, and all on it if there is a place for each.
        FString Wrong;
        for (const FIntPoint &On : {FIntPoint(4, 3), FIntPoint(8, 4), FIntPoint(12, 6), FIntPoint(12, 1)})
            for (int32 Networks = 1; Networks <= 4; ++Networks)
                for (int32 Count = 1; Count <= 90; ++Count)
                {
                    TArray<FHypermonitorsRow> Rows;
                    for (int32 Index = 0; Index < Count; ++Index)
                    {
                        FHypermonitorsRow &Row = Rows.AddDefaulted_GetRef();
                        Row.Id = Index + 1;
                        Row.Network = FString::FromInt(Index % Networks);
                    }
                    const TArray<FHypermonitorsTile> Out = Rules::Arrange(Rows, On);
                    const int32 Kept = Algo::CountIf(Out, [](const FHypermonitorsTile &Each) { return Each.Kind == Sensor; });
                    if (!Sound(Out, On) || Kept < (Networks == 1 ? FMath::Min(Count, On.X * On.Y) : 1))
                        Wrong += FString::Printf(TEXT(" %dx%d/%d/%d:%d"), On.X, On.Y, Networks, Count, Kept);
                }
        Check(Wrong.IsEmpty(), FString::Printf(TEXT("arranged boards%s"), Wrong.IsEmpty() ? TEXT(" are sound") : *Wrong.Left(300)));
    }
    void Boards()
    {
        using enum EHypermonitorsTile;
        FHypermonitorsScreenSettings Set;
        Set.Layout = EHypermonitorsLayout::Board;
        Mod->Sort();
        FHypermonitorsTile Graph = Tile(Sensor, 0, 0, 2, 1, Lister[2]->SessionId);
        Graph.bOwnLook = true;
        Graph.Look = EHypermonitorsFace::Graph;
        Screen->Configure(Set, {Lister[1]->SessionId}, {Graph, Tile(Sensor, 2, 0, 1, 1, 999999), Tile(List, 0, 1, 4, 2, 0, TEXT("alpha")), Tile(Heading, 3, 0, 1, 1, 0, TEXT("Plates"))});
        Check(Screen->GetTiles().Num() == 3 && Screen->GetTiles()[0].Sensor == Lister[2], FString::Printf(TEXT("a board keeps %d of 4 tiles (want 3: one sensor is unknown)"), Screen->GetTiles().Num()));
        Check(Listed().Equals(TEXT("Alfa Bravo Charlie")), FString::Printf(TEXT("a board is sent its tile's sensor and its list's: \"%s\""), *Listed()));
        const FHypermonitorsRow *Row = Screen->GetRows().FindByPredicate([this](const FHypermonitorsRow &Each) { return Each.Id == Lister[2]->SessionId; });
        Check(Row && Row->History == Lister[2]->GetHistory() && Screen->GetRows()[0].History.IsEmpty(), TEXT("only a tile that looks like a graph gets one"));
        Set.Layout = EHypermonitorsLayout::Auto;
        Screen->Configure(Set, Screen->GetPicked(), Screen->GetTiles());
        Check(Listed().Equals(TEXT("Alfa")) && Screen->GetTiles().Num() == 3, TEXT("another layout keeps the board for later"));

        float Down = 1500.f;
        for (UClass *Class : {AHypermonitorsHugeScreen::StaticClass(), AHypermonitorsGiantScreen::StaticClass(), AHypermonitorsStripScreen::StaticClass()})
        {
            auto *Big = Build<AHypermonitorsScreen>(Class, Base + FVector(-20000., Down, 0.), [](AHypermonitorsScreen *New) { New->SetStanding(true); });
            Down += 4000.f;
            const FVector Extent = Big->Frame->GetStaticMesh() ? Big->Frame->GetStaticMesh()->GetBoundingBox().GetSize() : FVector::ZeroVector;
            Check(FMath::Abs(Extent.X - Big->Size.X) < 10. && Extent.Z > Big->Size.Y && Extent.Z < Big->Size.Y + 60. && Big->Legs->GetStaticMesh(),
                  FString::Printf(TEXT("%s is %.0f x %.0f cm, with legs"), *GetNameSafe(Class), Extent.X, Extent.Z));
        }
    }
    /** As an update finds a save whose research was done before it. */
    void Unlocks()
    {
        auto *Recipes = AFGRecipeManager::Get(World);
        auto *Schematics = AFGSchematicManager::Get(World);
        const TSubclassOf<UFGRecipe> Huge = UHypermonitorsHugeScreenRecipe::StaticClass(), Strip = UHypermonitorsStripScreenRecipe::StaticClass();
        UClass *Research = LoadClass<UFGSchematic>(nullptr, TEXT("/Hypermonitors/Research_HypermonitorsScreens.Research_HypermonitorsScreens_C"));
        UHypermonitorsWorldModule::UnlockAdded(World);
        const bool bBefore = Recipes->IsRecipeAvailable(Huge);
        if (!Check(Research && !bBefore, TEXT("new screens stay locked until the research is done")))
            return;
        Schematics->GiveAccessToSchematic(Research, nullptr);
        Check(Recipes->IsRecipeAvailable(Huge) && Recipes->IsRecipeAvailable(Strip), TEXT("the research unlocks them"));
        auto *List = FindFProperty<FArrayProperty>(AFGRecipeManager::StaticClass(), TEXT("mAvailableRecipes"));
        if (!Check(List != nullptr, TEXT("the game's list of recipes")))
            return;
        List->ContainerPtrToValuePtr<TArray<TSubclassOf<UFGRecipe>>>(Recipes)->Remove(Huge);
        UHypermonitorsWorldModule::UnlockAdded(World);
        Check(Recipes->IsRecipeAvailable(Huge), TEXT("a save with the research done gets what an update added"));
    }
    /** Screens' pages: the size of a list on a normal and a large screen, in pixels, and what is on it. */
    void Pages()
    {
        using namespace HypermonitorsUi;
        using enum EHypermonitorsLayout;
        const FVector2D Small(926., 604.), Large(1926., 854.);
        const auto Is = [this](const TCHAR *What, const FPage &Got, int32 Columns, int32 Rows, bool bTiles, double Least) {
            Check(Got.Columns == Columns && Got.Rows == Rows && Got.bTiles == bTiles && Got.Scale >= Least,
                  FString::Printf(TEXT("page of %s: %d x %d%s at %.2f (want %d x %d%s from %.2f)"), What, Got.Columns, Got.Rows, Got.bTiles ? TEXT(" tiles") : TEXT(""), Got.Scale, Columns, Rows,
                                  bTiles ? TEXT(" tiles") : TEXT(""), Least));
        };
        const FVector2D OnSmall(900., Small.Y / 9.), OnLarge(900., Large.Y / 12.);
        Is(TEXT("4 on a large screen"), FitPage(Auto, 4, Large, OnLarge), 1, 4, false, 2.);
        Is(TEXT("1 on a large screen"), FitPage(Auto, 1, Large, OnLarge), 1, 1, true, 3.);
        Is(TEXT("16 on a large screen"), FitPage(Auto, 16, Large, OnLarge), 2, 8, false, 1.05);
        Is(TEXT("25 on a large screen"), FitPage(Auto, 25, Large, OnLarge), 2, 13, false, .9);
        Is(TEXT("40 on a large screen"), FitPage(Auto, 40, Large, OnLarge), 2, 10, false, 1.05);
        Is(TEXT("9 on a screen"), FitPage(Auto, 9, Small, OnSmall), 1, 9, false, .99);
        Is(TEXT("20 on a screen"), FitPage(Auto, 20, Small, OnSmall), 1, 10, false, .89);
        Is(TEXT("4 in one column"), FitPage(OneColumn, 4, Large, OnLarge), 1, 4, false, 2.);
        Is(TEXT("4 in two columns"), FitPage(TwoColumns, 4, Large, OnLarge), 2, 2, false, 1.05);
        Is(TEXT("40 in two narrow columns"), FitPage(TwoColumns, 40, Small, OnSmall), 2, 10, false, .6);
        Is(TEXT("4 tiles"), FitPage(Tiles, 4, Large, OnLarge), 2, 2, true, 1.5);
        Is(TEXT("40 tiles"), FitPage(Tiles, 40, Small, OnSmall), 2, 3, true, .7);
        Is(TEXT("nothing"), FitPage(Auto, 0, Small, OnSmall), 1, 1, true, 1.);
        const FVector2D Huge(3926., 1880.), OnHuge(900., Huge.Y / 24.);
        Is(TEXT("108 on a huge screen"), FitPage(Auto, 108, Huge, OnHuge), 4, 27, false, .8);
        Is(TEXT("192 on a huge screen"), FitPage(Auto, 192, Huge, OnHuge), 4, 24, false, .99);
        // Asked for so many a page: that many, unless they don't fit or there are no more than that.
        struct FAsk
        {
            int32 Count, PerPage, Want;
        };
        for (const auto &[Count, PerPage, Want] : {FAsk{100, 10, 10}, FAsk{100, 7, 7}, FAsk{100, 0, 100}, FAsk{5, 10, 0}, FAsk{150, 90, 90}, FAsk{192, 191, 96}})
        {
            int32 Shows = 0;
            const FPage Page = FitPage(Auto, Count, Huge, OnHuge, PerPage, Shows);
            Check((Want == 0 ? Shows >= Count : Shows == Want) && Page.Rows * Page.Columns >= Shows, FString::Printf(TEXT("%d sensors, %d a page asked: %d a page"), Count, PerPage, Shows));
        }
        FHypermonitorsScreenSettings Set;
        Set.Layout = EHypermonitorsLayout(200);
        Set.Sort = EHypermonitorsSort(200);
        Set.Clean();
        Check(Set.Layout == Auto && Set.Sort == EHypermonitorsSort::Name, TEXT("an unknown layout is automatic, an unknown order by name"));
    }
    void Blueprint()
    {
        Screen->Configure(Screen->GetSettings(), {Lister[0]->SessionId}, {Tile(EHypermonitorsTile::Sensor, 1, 1, 2, 1, Lister[0]->SessionId)});
        auto *Blueprints = AFGBlueprintSubsystem::Get(World);
        FBlueprintRecord Record;
        Record.BlueprintName = TEXT("HypermonitorsSelfTest");
        FBlueprintHeader Header = Blueprints->WriteBlueprintToArchive(Record, FTransform(Base), {Lister[0]->GetTarget(), Lister[0], Screen}, FIntVector(4, 4, 4));
        Blueprints->EnumerateBlueprints(); // or the game doesn't know the file it just wrote
        TArray<AFGBuildable *> Placed;
        Blueprints->LoadStoredBlueprint(Blueprints->CreateBlueprintDescriptor(Record, Header), FTransform(Base + FVector(0., -20000., 0.)), Placed);
        Later(3.f, [this, Placed] {
            const AHypermonitorsSensor *Sensor = nullptr;
            const AHypermonitorsScreen *Copy = nullptr;
            const AFGBuildableStorage *Holds = nullptr;
            for (const AFGBuildable *Each : Placed)
            {
                Sensor = Cast<AHypermonitorsSensor>(Each) ? Cast<AHypermonitorsSensor>(Each) : Sensor;
                Copy = Cast<AHypermonitorsScreen>(Each) ? Cast<AHypermonitorsScreen>(Each) : Copy;
                Holds = Cast<AFGBuildableStorage>(Each) ? Cast<AFGBuildableStorage>(Each) : Holds;
            }
            if (!Check(Sensor && Copy && Holds, FString::Printf(TEXT("a Blueprint placed %d of 3 buildings"), Placed.Num())))
                return;
            Check(Sensor->GetSettings().Name.Equals(TEXT("Bravo")) && Sensor->GetSettings().Network.Equals(TEXT("Alpha")) && Sensor->GetTarget() == Holds,
                  FString::Printf(TEXT("a copied sensor is \"%s\" on \"%s\", attached to %s"), *Sensor->GetSettings().Name, *Sensor->GetSettings().Network, *GetNameSafe(Sensor->GetTarget())));
            Check(Copy->GetRows().Num() == 1 && Copy->GetRows()[0].Id == Sensor->SessionId, TEXT("a copied screen shows the copied sensor"));
            Check(Copy->GetTiles().Num() == 1 && Copy->GetTiles()[0].Id == Sensor->SessionId && Copy->GetTiles()[0].Sensor == Sensor && Copy->GetTiles()[0].X == 1, TEXT("and so does its board"));
        });
    }

    void Readings()
    {
        Near(OnSlow, EHypermonitorsKind::Belt, 60.f, .05f, TEXT("a full Mk.1 belt"));
        Near(OnFast, EHypermonitorsKind::Belt, 270.f, .05f, TEXT("a full Mk.3 belt"));
        Check(*OnFast->GetReading().Item == Plate && !OnFast->GetReading().bMixed, TEXT("a belt's item"));
        Near(OnIngots, EHypermonitorsKind::Belt, 30.f, .05f, TEXT("a belt with 30 ingots a minute"));
        Near(OnSmelter, EHypermonitorsKind::Machine, 30.f, .05f, TEXT("a smelter"));
        Check(OnSmelter->GetReading().Status == EHypermonitorsStatus::Running && OnSmelter->GetReading().Extra > 0.f, TEXT("a smelter runs, on power"));
        Near(OnPipe, EHypermonitorsKind::Pipe, FluidWanted, .15f, TEXT("a pipe from a packager"));
        Near(OnTank, EHypermonitorsKind::Tank, OnTank->GetReading().Value, .01f, TEXT("a tank"));
        Check(FMath::Abs(OnTank->GetReading().Extra - FluidWanted) < FluidWanted * .25f && OnTank->GetReading().IsFluid(),
              FString::Printf(TEXT("a tank gains %.1f a minute (want %.1f)"), OnTank->GetReading().Extra, FluidWanted));
        Near(OnBox, EHypermonitorsKind::Storage, float(FastSink->GetStorageInventory()->GetNumItems(Plate)), .05f, TEXT("a container"));
        Check(OnUnpowered->GetReading().Status == EHypermonitorsStatus::NoPower && OnUnpowered->GetReading().Value == 0.f, TEXT("a constructor without power says so"));

        SinkReads(TEXT("a sink"));

        FPowerCircuitStats Stats;
        if (const UFGPowerCircuit *Circuit = Pole->GetPowerCircuit())
            Circuit->GetStats(Stats);
        Near(OnPole, EHypermonitorsKind::Grid, Stats.PowerConsumed, .05f, TEXT("a power pole"));
        Near(OnBurner, EHypermonitorsKind::Generator, Stats.PowerProduced, .05f, TEXT("a biomass burner"));
        Check(OnBurner->GetReading().Max > 0.f && OnPole->GetReading().Max >= OnBurner->GetReading().Max * .99f,
              FString::Printf(TEXT("capacity: burner %.1f MW, grid %.1f MW"), OnBurner->GetReading().Max, OnPole->GetReading().Max));
        Check(OnSlow->GetHistory().Num() >= 8 && OnSlow->GetHistory().Num() <= 60, FString::Printf(TEXT("%d points of history"), OnSlow->GetHistory().Num()));
    }

    /** A monitor over each port of each machine, aimed at the port itself, and the grid on a constructor's side. */
    void Placing()
    {
        Check(Machines.Num() == 23, FString::Printf(TEXT("%d of 23 machines to put monitors on"), Machines.Num()));
        if (FindObject<UPackage>(nullptr, TEXT("/Script/Hyperstorage")))
            Check(Tanks.Num() == 8, FString::Printf(TEXT("%d of Hyperstorage's 8 tanks"), Tanks.Num()));
        for (const AHypermonitorsSensor *On : OnTanks)
        {
            const FHypermonitorsReading &Read = On->GetReading();
            Check(Read.Kind == EHypermonitorsKind::Tank && FMath::IsNearlyEqual(Read.Value, InTanks, .01) && Read.Max >= 400.f && FMath::Abs(Read.Extra) < .1f,
                  FString::Printf(TEXT("%s holds %.1f of %.0f m3"), *GetNameSafe(On->GetTarget()), Read.Value, Read.Max));
        }
        Machines.Append(Tanks);
        Machines.Append(Others);
        // How far in front of its port a panel ends up, as measured on the exported collision.
        const TMap<FString, double> Want = {{TEXT("Build_ConstructorMk1_C Input0"), 100.}, {TEXT("Build_ConstructorMk1_C Output0"), 128.}, {TEXT("Build_Blender_C Input0"), 18.},
                                            {TEXT("Build_OilRefinery_C Input0"), 49.}};
        int32 Known = 0;
        for (const AFGBuildable *Machine : Machines)
        {
            int32 Ports = 0, Over = 0;
            FString Far;
            TInlineComponentArray<UFGConnectionComponent *> All(Machine);
            for (const UFGConnectionComponent *Port : All)
            {
                if (!Port->IsA<UFGFactoryConnectionComponent>() && !Port->IsA<UFGPipeConnectionComponentBase>())
                    continue;
                ++Ports;
                const FVector From = Port->GetComponentLocation(), Way = Port->GetComponentRotation().Vector();
                FVector At, Out;
                const bool bOver = AHypermonitorsSensorHologram::OverPort(*Machine, From + Way * 50., At, Out);
                Over += bOver;
                const double Front = (At - From) | Way;
                Far += bOver ? FString::Printf(TEXT(" %s %.0f"), *Port->GetName(), Front) : FString::Printf(TEXT(" %s none"), *Port->GetName());
                if (const double *Wanted = Want.Find(Machine->GetClass()->GetName() + TEXT(" ") + Port->GetName()))
                    Known += bOver && FMath::Abs(Front - *Wanted) < 3. && FMath::Abs(((At - From) | FVector::CrossProduct(FVector::UpVector, Way))) < .1;
            }
            Check(AHypermonitorsSensor::KindOf(Machine) != EHypermonitorsKind::None && Over == Ports,
                  FString::Printf(TEXT("%s takes a monitor, %d of its %d ports:%s"), *Machine->GetClass()->GetName(), Over, Ports, *Far));
        }
        Check(Known == Want.Num(), FString::Printf(TEXT("%d of %d ports as far out as measured"), Known, Want.Num()));

        // Its flat +X side is hit at some height; two aims a hand apart end up on the same point of the grid.
        const AFGBuildable *Side = Machines.IsValidIndex(14) ? Machines[14] : nullptr; // a storage container
        if (!Check(Side != nullptr, TEXT("a container for the grid")))
            return;
        const FVector Middle = Side->GetActorLocation(), Out = FVector::XAxisVector;
        FHitResult Hit;
        if (Check(World->LineTraceSingleByChannel(Hit, Middle + FVector(600., 108., 208.), Middle + FVector(0., 108., 208.), AHypermonitorsSensorHologram::BuildGunChannel), TEXT("a container's side")))
        {
            const FVector One = AHypermonitorsSensorHologram::OnSurfaceGrid(*Side, Hit.ImpactPoint, Out) - Middle;
            const FVector Two = AHypermonitorsSensorHologram::OnSurfaceGrid(*Side, FVector(Hit.ImpactPoint) + FVector(0., -20., -15.), Out) - Middle;
            Check(One.Equals(Two, .1) && FMath::IsNearlyEqual(One.Y, 100., .1) && FMath::IsNearlyEqual(One.Z, 200., .1),
                  FString::Printf(TEXT("the grid on a container's side: %s and %s"), *One.ToCompactString(), *Two.ToCompactString()));
        }
        FVector At, Way;
        // All over the sides of every machine: never pulled in or further out than allowed, and moving it again changes nothing.
        int32 Tried = 0, Moved = 0, Bad = 0;
        double Most = 0.;
        for (const AFGBuildable *Machine : Machines)
            for (const FVector &Way : {FVector::XAxisVector, -FVector::XAxisVector, FVector::YAxisVector, -FVector::YAxisVector})
                for (int32 Across = -300; Across <= 300; Across += 150)
                    for (int32 Up = 100; Up <= 400; Up += 150)
                    {
                        const FVector Aim = Machine->GetActorLocation() + FVector::CrossProduct(FVector::UpVector, Way) * Across + FVector(0., 0., Up);
                        if (!World->LineTraceSingleByChannel(Hit, Aim + Way * 2000., Aim, AHypermonitorsSensorHologram::BuildGunChannel) || FMath::Abs(Hit.ImpactNormal.Z) > .7f)
                            continue;
                        const FVector From = Hit.ImpactPoint, Face = Hit.ImpactNormal, Panel = AHypermonitorsSensorHologram::InFront(*Machine, From, Face);
                        const double Off = (Panel - From) | Face;
                        ++Tried;
                        Moved += Off > 5.;
                        Most = FMath::Max(Most, Off);
                        const double Again = (AHypermonitorsSensorHologram::InFront(*Machine, From + Face * .5, Face) - From) | Face;
                        // What is just out of reach from the one start can be in reach from the other: no fault.
                        const bool bEdge = Off > 99. || Again > 99.;
                        const bool bBad = Off < 0. || Off > AHypermonitorsSensorHologram::MaxStandOff + .1 || !Panel.Equals(From + Face * Off, .1) || (Off > 1. && !bEdge && FMath::Abs(Again - Off) > .2);
                        Bad += bBad;
                        if (bBad || (Off > 1. && FMath::Abs(Again - Off) > .2))
                            UE_LOG(LogHypermonitors, Display, TEXT("SELFTEST panel on %s at %s facing %s: %.2f out, then %.2f%s"), *GetNameSafe(Machine->GetClass()),
                                   *(From - Machine->GetActorLocation()).ToCompactString(), *Face.ToCompactString(), Off, Again, bBad ? TEXT(", WRONG") : TEXT(""));
                    }
        Check(Tried > 100 && Moved > 10 && Moved < Tried && !Bad,
              FString::Printf(TEXT("panels clear what sticks out: %d places, %d moved out, at most %.0f cm, %d wrong"), Tried, Moved, Most, Bad));
        Check(!AHypermonitorsSensorHologram::OverPort(*Side, Middle + FVector(250., 0., 200.), At, Way), TEXT("away from the ports nothing snaps to them"));
    }

    void SinkReads(const TCHAR *What)
    {
        Near(OnSink, EHypermonitorsKind::Sink, 270.f, .05f, What);
        const FHypermonitorsReading &Read = OnSink->GetReading();
        int32 Each = 0;
        EResourceSinkTrack Track;
        AFGResourceSinkSubsystem::Get(World)->FindResourceSinkPointsForItem(Plate, Each, Track);
        Check(*Read.Item == Plate && Read.Status == EHypermonitorsStatus::Running && Each > 0 && FMath::IsNearlyEqual(Read.Extra, Read.Value * Each, 1.f) && Read.Coupons > 0.f,
              FString::Printf(TEXT("%s: %.0f points and %.3f coupons a minute, %d a plate"), What, Read.Extra, Read.Coupons, Each));
    }
    void Speed()
    {
        TArray<AFGBuildable *> Many;
        for (int32 Index = 0; Index < 500; ++Index)
        {
            const bool bBelt = Index % 2 == 0;
            AHypermonitorsSensor *Sensor = bBelt ? Sense(OnSlow->GetTarget(), OnSlow->GetActorLocation(), EHypermonitorsMount::Belt)
                                                 : Sense(SlowSource, SlowSource->GetActorLocation() + FVector(0., 0., 200.));
            FHypermonitorsSensorSettings Set;
            Set.Name = FString::Printf(TEXT("Line %d"), Index * 7919 % 500);
            Set.Face = EHypermonitorsFace::Graph;
            Sensor->Configure(Set);
            Sensor->History.Init(1.f, 60);
            Many.Add(Sensor);
        }
        AHypermonitorsScreen *Last = nullptr;
        for (int32 Index = 0; Index < 20; ++Index)
        {
            Last = Build<AHypermonitorsScreen>(AHypermonitorsLargeScreen::StaticClass(), Base + FVector(-12000., 1000. * Index, 0.));
            FHypermonitorsScreenSettings Set;
            Set.bAllNetworks = true;
            Last->Configure(Set, {});
            Many.Add(Last);
        }
        const auto Time = [](TFunctionRef<void()> What) {
            const double Start = FPlatformTime::Seconds();
            for (int32 Round = 0; Round < 10; ++Round)
                What();
            return (FPlatformTime::Seconds() - Start) * 100.; // ms each
        };
        const double Sampling = Time([this] { Mod->SampleAll(); }), Building = Time([this] { Mod->RebuildAll(); });
        Check(Sampling < 5. && Building < 5., FString::Printf(TEXT("500 sensors sampled in %.3f ms, 20 screens rebuilt in %.3f ms"), Sampling, Building));
        // No limit, in as many network messages as it takes; put together again as a client does.
        const int32 All = Mod->GetSensors().Num();
        const TArray<FHypermonitorsRow> Whole = Last->GetRows();
        Check(All >= 500 && Whole.Num() == All && Last->Sent.Num() == AHypermonitorsScreen::RowsPerPart && Last->Parts.Num() == (All - 1) / AHypermonitorsScreen::RowsPerPart,
              FString::Printf(TEXT("%d rows of %d sensors, in 1 + %d parts"), Whole.Num(), All, Last->Parts.Num()));
        TArray<FHypermonitorsRow> Next = Whole;
        Next[0].Reading.Value += .01f;
        Next[1].Reading.Value += 100.f;
        FHypermonitorsRow::Settle(Next, Whole);
        Check(Next[0].Reading.Value == Whole[0].Reading.Value && Next[1].Reading.Value != Whole[1].Reading.Value, TEXT("only rows that changed are sent again"));
        int32 Graphs = 0;
        for (const FHypermonitorsRow &Row : Whole)
            Graphs += Row.History.Num() == 60;
        Check(Graphs >= 500, FString::Printf(TEXT("%d rows send their graph (want 500 or more)"), Graphs));
        Last->Gather();
        Check(!FHypermonitorsRow::Differ(Whole, Last->GetRows()), TEXT("the parts make the same list"));
        const TWeakObjectPtr<AHypermonitorsRows> Tail = Last->Parts.Last();
        TArray<int32> Ids;
        for (int32 Index = 0; Index < 108; ++Index)
            Ids.Add(CastChecked<AHypermonitorsSensor>(Many[Index])->SessionId);
        Last->Configure({}, Ids);
        Check(Last->GetPicked() == Ids && Last->GetRows().Num() == 108, FString::Printf(TEXT("%d of 108 picked sensors shown"), Last->GetRows().Num()));
        Check(Last->Parts.Num() == 2 && !Tail.IsValid(), FString::Printf(TEXT("a shorter list has %d more parts (want 2)"), Last->Parts.Num()));
        FHypermonitorsScreenSettings AsPicked;
        AsPicked.bAlarmsFirst = false;
        Last->Configure(AsPicked, Ids);
        const bool bWas = Last->bInAlarm;
        CastChecked<AHypermonitorsSensor>(Many[107])->Reading.Alarm = EHypermonitorsAlarm::High;
        Last->Rebuild();
        Check(!bWas && Last->bInAlarm && Last->Parts[1]->Rows.Last().Reading.Alarm == EHypermonitorsAlarm::High, TEXT("an alarm in the last part lights the frame"));
        const TWeakObjectPtr<AHypermonitorsRows> Part = Last->Parts[0];
        const FVector At = Last->GetActorLocation();
        Check(Part->IsNetRelevantFor(nullptr, nullptr, At + FVector(0., 1000., 0.)) && !Part->IsNetRelevantFor(nullptr, nullptr, At + FVector(0., 50000., 0.)), TEXT("only players near a screen are sent its rows"));
        for (AFGBuildable *Each : Many)
            Each->Destroy();
        Check(!Part.IsValid(), TEXT("a screen takes its parts along"));
    }

    void Replace()
    {
        // The feed stops: 0 soon after. The belt is replaced, as an upgrade does, and the constructor taken away.
        FastSource->GetStorageInventory()->Empty();
        // A sink's belt goes, and another takes its place.
        IFGDismantleInterface::Execute_Dismantle(SinkBelt);
        Later(5.f, [this] {
            Check(OnSink->GetTarget() == Sink && OnSink->GetReading().Kind == EHypermonitorsKind::Sink && OnSink->GetReading().Value == 0.f,
                  FString::Printf(TEXT("a sink without a belt reads %.1f, on %s"), OnSink->GetReading().Value, *GetNameSafe(OnSink->GetTarget())));
            Check(Belt(Factory(TEXT("ConveyorBeltMk3/Build_ConveyorBeltMk3")), SinkSource, Sink) != nullptr, TEXT("a sink's new belt"));
        });
        FHypermonitorsSensorSettings Low;
        Low.AlarmBelow = 10.f;
        OnUnpowered->Configure(Low);
        // Another right beside it, and a sensor on the seam: it must not move over.
        auto *Neighbour = Build<AFGBuildableManufacturer>(Unpowered->GetClass(), Unpowered->GetActorLocation() + FVector(800., 0., 0.));
        AHypermonitorsSensor *OnSeam = Sense(Unpowered, Unpowered->GetActorLocation() + FVector(400., 0., 200.));
        OnSeam->Sample(.5f);
        const FTransform Place = Unpowered->GetActorTransform();
        UClass *Constructor = Unpowered->GetClass();
        IFGDismantleInterface::Execute_Dismantle(Unpowered);
        Later(2.f, [this, Neighbour, OnSeam, Place, Constructor] {
            Check(Neighbour && !OnSeam->GetTarget(), FString::Printf(TEXT("a sensor does not move to the building next door (%s)"), *GetNameSafe(OnSeam->GetTarget())));
            auto *Again = Build<AFGBuildableManufacturer>(Constructor, Place.GetLocation());
            for (int32 Index = 0; Index < 60; ++Index)
                OnSeam->Sample(1.f);
            Check(Again && OnSeam->GetTarget() == Again, FString::Printf(TEXT("a sensor finds the machine built again (%s)"), *GetNameSafe(OnSeam->GetTarget())));
            IFGDismantleInterface::Execute_Dismantle(Again); // OnUnpowered is on the same spot
        });
        Later(25.f, [this] {
            Check(OnFast->GetReading().Value == 0.f, FString::Printf(TEXT("a belt that ran dry reads %.1f"), OnFast->GetReading().Value));
            Check(OnUnpowered->GetReading().Kind == EHypermonitorsKind::None && OnUnpowered->GetReading().Alarm == EHypermonitorsAlarm::None && !OnUnpowered->GetTarget(),
                  TEXT("a sensor whose machine is gone reads nothing, without an alarm"));
            TArray<AActor *> Children;
            IFGDismantleInterface::Execute_GetChildDismantleActors(Fast, Children);
            Check(!Children.Contains(OnFast), TEXT("a belt does not take its sensor along"));
            UClass *Class = Fast->GetClass();
            IFGDismantleInterface::Execute_Dismantle(Fast);
            Later(3.f, [this, Class] {
                Check(OnFast->GetReading().Kind == EHypermonitorsKind::None, TEXT("its belt gone, it reads nothing"));
                Fill(FastSource->GetStorageInventory(), Plate, 4800);
                FastSink->GetStorageInventory()->Empty();
                Fast = Belt(Class, FastSource, FastSink);
                Later(35.f, [this] {
                    Check(Fast && OnFast->GetTarget() == Fast, FString::Printf(TEXT("a new belt at the same place is found (%s)"), *GetNameSafe(OnFast->GetTarget())));
                    Near(OnFast, EHypermonitorsKind::Belt, 270.f, .05f, TEXT("the new belt"));
                    Keep();
                    Finish();
                });
            });
        });
    }

    // --- Drone ports ---
    void BuildPorts()
    {
        UClass *Port = Factory(TEXT("DroneStation/Build_DroneStation"));
        const FVector Middle = Base + FVector(-60000., 60000., 0.);
        Sends = Build<AFGBuildableDroneStation>(Port, Middle);
        Takes = Build<AFGBuildableDroneStation>(Port, Middle + FVector(30000., 0., 0.));
        UClass *Class = LoadClass<AFGDroneVehicle>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/DroneStation/BP_DroneTransport.BP_DroneTransport_C"));
        if (!Check(Sends && Takes && Class, TEXT("two drone ports")))
            return;
        // 100 MW each, and a burner makes 30; Feed keeps them going with the sink's.
        bool bPowered = Join(Sends, Takes);
        for (int32 Index = 0; Index < 8; ++Index)
            if (auto *Each = Build<AFGBuildableGeneratorFuel>(Factory(TEXT("GeneratorBiomass/Build_GeneratorBiomass_Automated")), Middle + FVector(2000. * Index, 8000., 0.)))
            {
                SinkBurners.Add(Each);
                bPowered &= Join(Sends, Each);
            }
        Check(bPowered, TEXT("power for the drone ports"));
        const FTransform Where(Sends->GetActorRotation(), Sends->GetDroneDockingLocation());
        auto *Drone = World->SpawnActorDeferred<AFGDroneVehicle>(Class, Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        for (const TCHAR *Name : {TEXT("mDockingSequenceDuration"), TEXT("mTakeoffSequenceDuration"), TEXT("mTravelStartSequenceDuration")})
            if (const auto *Field = FindFProperty<FFloatProperty>(AFGDroneVehicle::StaticClass(), Name)) // short trips, or this takes all day
                Field->SetPropertyValue_InContainer(Drone, 3.f);
        Drone->FinishSpawning(Where);
        Sends->SetStationDrone(Drone);
        if (Drone->GetHomeStation() != Sends)
            Drone->SetHomeStation(Sends);
        Takes->GetInfo()->SetBuildingTag_Implementation(TEXT("Iron Hub"));
        Sends->GetInfo()->PairStation(Takes->GetInfo());
        OnSends = Sense(Sends, Sends->GetActorLocation() + FVector(0., 0., 900.));
        OnTakes = Sense(Takes, Takes->GetActorLocation() + FVector(0., 0., 900.));
        UClass *Battery = Load<UFGItemDescriptor>(TEXT("Resource/Parts/Battery/Desc_Battery"));
        World->GetTimerManager().SetTimer(PortTimer, FTimerDelegate::CreateWeakLambda(Mod, [this, Drone, Battery] {
            Fill(Sends->GetFuelInventory(), Battery, 200);
            Fill(Sends->GetInputInventory(), Plate, 3600);
            if (Takes->GetOutputInventory()->GetNumItems(Plate) > 3600)
                Takes->GetOutputInventory()->Remove(Plate, 1800);
            const bool bHome = Drone->GetDockedStation() == Sends;
            if (bWasHome && !bHome)
            {
                Left.Add(World->GetTimeSeconds());
                Aboard = Drone->GetStorageInventory()->GetNumItems(Plate);
            }
            bWasHome = bHome;
            const FHypermonitorsReading &Now = OnSends->GetReading();
            bFlew |= Now.Status == EHypermonitorsStatus::Flying && Now.Place.Equals(TEXT("Iron Hub")) && Now.Away > 0.f && Now.Away <= 300.f;
        }), .5f, true);
    }
    void Ports()
    {
        if (!OnSends || !OnTakes)
            return;
        const float Trip = Left.Num() > 1 ? (Left.Last() - Left[0]) / (Left.Num() - 1) : 0.f, Want = Trip > 0.f ? Aboard * 60.f / Trip : 0.f;
        UE_LOG(LogHypermonitors, Display, TEXT("SELFTEST ports: %d trips of %.1f s with %d plates; the game says %.0f + %.0f a minute and %.1f s"), Left.Num(), Trip, Aboard,
               Sends->GetInfo()->GetAverageTotalIncomingItemRate(), Sends->GetInfo()->GetAverageTotalOutgoingItemRate(), Sends->GetInfo()->GetAverageRoundTripTime());
        Near(OnSends, EHypermonitorsKind::DronePort, Want, .15f, TEXT("the port that sends"));
        Near(OnTakes, EHypermonitorsKind::DronePort, Want, .15f, TEXT("the port that takes"));
        Check(*OnTakes->GetReading().Item == Plate && !OnTakes->GetReading().bMixed, TEXT("a port's item"));
        Check(bFlew, TEXT("a port says where its drone flies and how far it is"));
        const FHypermonitorsReading &Read = OnSends->GetReading();
        Check(FMath::Abs(Read.Extra - Trip) < Trip * .25f, FString::Printf(TEXT("a round trip reads %.0f s (want %.0f)"), Read.Extra, Trip));
        UE_LOG(LogHypermonitors, Display, TEXT("SELFTEST ports say \"%s\" and \"%s\""), *HypermonitorsText::Detail(Read).ToString(), *HypermonitorsText::Detail(OnTakes->GetReading()).ToString());
        Chosen(OnTakes, EHypermonitorsMetric::Stock, float(Takes->GetOutputInventory()->GetNumItems(Plate)), .01f, TEXT("a port's stock"));
        Chosen(OnSends, EHypermonitorsMetric::RoundTrip, Trip, .25f, TEXT("a port's round trip"));
        World->GetTimerManager().ClearTimer(PortTimer);
    }

    // --- What is shown ---
    /** By hand, so nothing else samples in between; and back to the main number. */
    void Chosen(AHypermonitorsSensor *Sensor, EHypermonitorsMetric Metric, float Want, float Within, const TCHAR *What)
    {
        FHypermonitorsSensorSettings Set = Sensor->GetSettings();
        Set.Metric = Metric;
        Sensor->Configure(Set);
        Sensor->Sample(.01f);
        const FHypermonitorsReading &R = Sensor->GetReading();
        Check(R.Metric == Metric && FMath::Abs(R.Value - Want) <= FMath::Abs(Want) * Within + .05f && Sensor->GetHistory().IsEmpty(),
              FString::Printf(TEXT("%s: \"%s\", %.2f of %.2f (want %.2f); \"%s\""), What, *HypermonitorsText::Value(R).ToString(), R.Value, R.Max, Want, *HypermonitorsText::Detail(R).ToString()));
        Set.Metric = EHypermonitorsMetric::Main;
        Sensor->Configure(Set);
        Sensor->Sample(.01f);
    }
    /** The pins of a player who isn't really there. */
    AFGPlayerState *Holder = nullptr;
    TWeakObjectPtr<AHypermonitorsProbe> BeltProbe, BoxProbe, Loose;
    void Handheld()
    {
        // A spawned one, as in the hand: the class defaults can be right while it has no pose.
        auto *Held = World->SpawnActor<AHypermonitorsHandheld>();
        const UClass *Scanner = LoadClass<AFGEquipment>(nullptr, TEXT("/Game/FactoryGame/Equipment/ObjectScanner/Equip_ObjectScanner.Equip_ObjectScanner_C"));
        if (!Check(Held && Scanner, TEXT("a handheld and the Object Scanner to compare")))
            return;
        for (const FName Name : AHypermonitorsHandheld::HeldAs)
        {
            const FProperty *Property = AFGEquipment::StaticClass()->FindPropertyByName(Name);
            Check(Property && Property->Identical_InContainer(Held, Scanner->GetDefaultObject()), FString::Printf(TEXT("a handheld's %s is the Object Scanner's"), *Name.ToString()));
        }
        const auto *Pose = CastField<FObjectPropertyBase>(AFGEquipment::StaticClass()->FindPropertyByName(TEXT("mIdlePoseAnimation")));
        Check(Pose && Pose->GetObjectPropertyValue_InContainer(Held) && Held->mEquipMontage.Montages.Num() > 0, TEXT("a handheld has an idle pose and an equip animation"));
        Check(Held->Model && Held->Model->GetStaticMesh() && Held->Model->GetMaterialIndex(TEXT("factory")) != INDEX_NONE && Held->Model->GetMaterialIndex(TEXT("light")) != INDEX_NONE,
              TEXT("the handheld's model and its slots"));
        Held->Destroy();
        const TSubclassOf<UFGItemDescriptor> Item = UHypermonitorsHandheldDescriptor::StaticClass();
        Check(UFGEquipmentDescriptor::GetEquipmentClass(Item) == AHypermonitorsHandheld::StaticClass(), TEXT("the handheld's item is the handheld"));
        Check(UFGItemDescriptor::GetStackSize(Item) == 1, FString::Printf(TEXT("%d handhelds in a stack (want 1)"), UFGItemDescriptor::GetStackSize(Item)));
        Check(UFGItemDescriptor::GetForm(Item) == EResourceForm::RF_SOLID, TEXT("the handheld goes in the inventory"));
        Check(GetNameSafe(UFGItemDescriptor::GetItemMesh(Item)).Equals(TEXT("SM_HypermonitorsHandheldItem")), FString::Printf(TEXT("the handheld's item mesh is %s"), *GetNameSafe(UFGItemDescriptor::GetItemMesh(Item))));
        Check(UFGItemDescriptor::GetSmallIcon(Item) != nullptr, TEXT("the handheld's icon"));
        Check(UFGItemDescriptor::GetCategory(Item) != nullptr, TEXT("the handheld's category"));
        const TSubclassOf<UFGRecipe> Recipe = UHypermonitorsHandheldRecipe::StaticClass();
        const TArray<TSubclassOf<UObject>> Makers = UFGRecipe::GetProducedIn(Recipe);
        Check(Makers.Num() == 1 && Makers[0] && Makers[0]->GetName().Contains(TEXT("Workshop")) && UFGRecipe::GetProducts(Recipe).Num() == 1 && UFGRecipe::GetIngredients(World, Recipe).Num() == 3,
              TEXT("the handheld is made at the Equipment Workshop"));

        // The dashboard. Loose, BeltProbe and BoxProbe are from Probes(), 100 s ago.
        TArray<AHypermonitorsSensor *> Pins = Mod->PinsOf(Holder);
        Check(Pins.Num() == 2 && Pins[0] == BeltProbe && Pins[1] == BoxProbe, FString::Printf(TEXT("%d pins, in order (want 2)"), Pins.Num()));
        Check(!Loose.IsValid(), TEXT("a probe nobody scans or pinned goes away"));
        if (Check(BeltProbe.IsValid() && BoxProbe.IsValid(), TEXT("pinned probes stay")))
        {
            Check(!Mod->GetSensors().Contains(BeltProbe.Get()) && Mod->Find(BeltProbe->SessionId) == BeltProbe && BeltProbe->IsHidden() && !BeltProbe->GetActorEnableCollision() && !BeltProbe->GetIsReplicated(),
                  TEXT("a probe is on no network, unseen and not in the way"));
            Near(BeltProbe.Get(), EHypermonitorsKind::Belt, OnFast->GetReading().Value, .1f, TEXT("a scanned belt, as its sensor"));
            Near(BoxProbe.Get(), EHypermonitorsKind::Storage, OnBox->GetReading().Value, .05f, TEXT("a scanned container, as its sensor"));
            Check(Mod->ReaderOf(OnFast->GetTarget()) == OnFast, TEXT("a scan uses the sensor a building has"));
            Check(Mod->ReaderOf(Screen) == nullptr && Mod->ReaderOf(nullptr) == nullptr, TEXT("nothing to read on a screen, or nowhere"));
            const FHypermonitorsScan OfBox = AHypermonitorsHandheld::Look(OnBox->GetTarget(), BoxProbe.Get());
            Check(OfBox.Building == OnBox->GetTarget()->GetClass() && OfBox.Row.Reading.Kind == EHypermonitorsKind::Storage && OfBox.More.Num() == 2 && OfBox.More[0].Metric == EHypermonitorsMetric::Percent && !OfBox.bMeasuring,
                  FString::Printf(TEXT("a scan of a container has %d more numbers (want 2)"), OfBox.More.Num()));
            const FHypermonitorsScan OfScreen = AHypermonitorsHandheld::Look(Screen, nullptr);
            Check(OfScreen.bScreen && OfScreen.Listed.Num() == FMath::Min(Screen->GetRows().Num(), AHypermonitorsHandheld::MaxRows), TEXT("a scan of a screen lists what is on it"));
            Check(!AHypermonitorsHandheld::Look(nullptr, nullptr).Building && OfBox.DiffersFrom(OfScreen) && !OfBox.DiffersFrom(OfBox), TEXT("no scan, and scans that differ"));
        }

        FHypermonitorsScreenSettings Set;
        Set.bAllNetworks = true;
        Mod->Arrange(Holder, Set, {OnPipe->SessionId, OnFast->SessionId, OnPipe->SessionId, 999999});
        Pins = Mod->PinsOf(Holder);
        Check(Pins.Num() == 2 && Pins[0] == OnPipe && Pins[1] == OnFast, FString::Printf(TEXT("%d pins, each once (want 2)"), Pins.Num()));
        const auto Listed = [&](int32 &More) {
            const FHypermonitorsPins &Of = *Mod->DashboardOf(Holder);
            double Sorted = -1000.;
            return AHypermonitorsScreen::List(*Mod, Of.Settings, Of.Sensors, Of.Tiles, {}, Sorted, AHypermonitorsHandheld::MaxRows, More);
        };
        int32 More = 0;
        TArray<FHypermonitorsRow> Rows = Listed(More);
        Check(Rows.Num() == 2 && Rows[0].Id == OnPipe->SessionId && More == 0, TEXT("a handheld shows the pins"));
        const FHypermonitorsSensorSettings Was = OnFast->GetSettings();
        FHypermonitorsSensorSettings Low = Was;
        Low.AlarmBelow = 100000.f;
        OnFast->Configure(Low);
        OnFast->Sample(.5f);
        OnFast->Sample(.5f); // an alarm takes two
        Rows = Listed(More);
        Check(Rows.Num() == 2 && Rows[0].Id == OnFast->SessionId, TEXT("a pin in alarm goes first"));
        OnFast->Configure(Was);
        Check(Mod->TogglePin(Holder, OnPipe) && Mod->TogglePin(Holder, OnFast) && Mod->PinsOf(Holder).IsEmpty(), TEXT("pinning again takes it off"));
        Rows = Listed(More);
        Check(Rows.Num() == FMath::Min(Mod->GetSensors().Num(), AHypermonitorsHandheld::MaxRows) && Rows.Num() + More == Mod->GetSensors().Num(),
              FString::Printf(TEXT("without pins it shows %d sensors and leaves out %d"), Rows.Num(), More));

        // On a Board a pin is a tile.
        Set.Layout = EHypermonitorsLayout::Board;
        Mod->Arrange(Holder, Set, {OnPipe->SessionId}, {Tile(EHypermonitorsTile::Heading, 0, 0, 4, 1, 0, TEXT("Mine")), Tile(EHypermonitorsTile::Heading, 3, 0, 4, 1)});
        const FHypermonitorsPins &Dash = *Mod->DashboardOf(Holder);
        Check(Dash.Tiles.Num() == 1 && Mod->PinsOf(Holder).IsEmpty() && Dash.Sensors.Num() == 1, TEXT("a dashboard's board keeps the grid's rules, and the other layouts' pins"));
        Check(Mod->TogglePin(Holder, OnFast) && Dash.Tiles.Num() == 2 && Dash.Tiles[1].Y == 1 && Mod->PinsOf(Holder).Num() == 1, TEXT("a pin takes a free place on the board"));
        Rows = Listed(More);
        Check(Rows.Num() == 1 && Rows[0].Id == OnFast->SessionId, TEXT("a board shows what is on it"));
        Mod->Arrange(Holder, Set, {}, {Tile(EHypermonitorsTile::Heading, 0, 0, 4, 4)});
        Check(!Mod->TogglePin(Holder, OnFast) && Mod->PinsOf(Holder).IsEmpty(), TEXT("no pin on a full board"));
        Check(!Mod->TogglePin(nullptr, OnFast) && !Mod->TogglePin(Holder, nullptr) && Mod->PinsOf(nullptr).IsEmpty(), TEXT("no pin of nobody or nothing"));
        if (BoxProbe.IsValid())
            Mod->Arrange(Holder, Set, {BoxProbe->SessionId}); // or it would be gone before the save
    }
    /** Early: what they read is checked in Handheld. */
    void Probes()
    {
        Holder = World->SpawnActor<AFGPlayerState>();
        BeltProbe = Mod->Probe(OnFast->GetTarget());
        BoxProbe = Mod->Probe(OnBox->GetTarget());
        Loose = Mod->Probe(OnPole->GetTarget());
        Check(BeltProbe.IsValid() && BoxProbe.IsValid() && Loose.IsValid() && Loose->GetReading().Kind == EHypermonitorsKind::Grid, TEXT("probes read a building at once"));
        Check(BeltProbe.IsValid() && BeltProbe->IsCounting(), TEXT("a belt takes a while to count"));
        Check(Mod->TogglePin(Holder, BeltProbe.Get()) && Mod->TogglePin(Holder, BoxProbe.Get()), TEXT("pin two buildings without a sensor"));
    }

    void Choices()
    {
        using enum EHypermonitorsMetric;
        const FHypermonitorsReading Burns = OnBurner->GetReading(), Smelts = OnSmelter->GetReading(), Holds = OnTank->GetReading(), Sinks = OnSink->GetReading();
        Chosen(OnBurner, FuelUse, Burns.Item ? Burns.Value * 60.f / UFGItemDescriptor::GetEnergyValue(Burns.Item) : -1.f, .1f, TEXT("a burner's fuel use"));
        Chosen(OnBurner, FuelLeft, float(Burner->GetFuelInventory()->GetNumItems(Burns.Item)), .05f, TEXT("a burner's fuel left"));
        if (AHypermonitorsSensor *OnCoal = Coal ? Sense(Coal, Coal->GetActorLocation()) : nullptr; Check(OnCoal != nullptr, TEXT("a sensor on a coal generator")))
        {
            Chosen(OnCoal, FuelLeft, 60.f, .02f, TEXT("coal left, not the water"));
            FHypermonitorsSensorSettings Low = OnCoal->GetSettings();
            Low.Metric = FuelLeft;
            Low.AlarmBelow = 20.f;
            OnCoal->Configure(Low);
            const auto *Copy = CastChecked<UHypermonitorsSensorClipboard>(OnCoal->CopySettings_Implementation());
            const FHypermonitorsSensorSettings Same = OnCoal->Pasting(*Copy), Other = OnFast->Pasting(*Copy);
            Check(Same.Metric == FuelLeft && Same.AlarmBelow == 20.f && Other.Metric == Main && Other.AlarmBelow < 0.f, TEXT("a pasted alarm stays only on the same kind"));
            OnCoal->Destroy();
        }
        for (const float Each : {.24f, 1.04f, 25.f})
        {
            FHypermonitorsReading Tickets;
            Tickets.Kind = EHypermonitorsKind::Sink;
            Tickets.Metric = Coupons;
            FText Number, Unit;
            Tickets.Value = Each;
            HypermonitorsUi::Headline(Tickets, Number, Unit);
            Check(Number.ToString() == FString::SanitizeFloat(Each, 0) && !Unit.IsEmpty(), FString::Printf(TEXT("coupons split: \"%s\" \"%s\""), *Number.ToString(), *Unit.ToString()));
        }
        Chosen(OnBurner, Percent, 100.f * Burns.Share(), .1f, TEXT("a burner's load"));
        Chosen(OnSmelter, Percent, 100.f * Smelts.Share(), .05f, TEXT("a smelter's efficiency"));
        Chosen(OnSmelter, Power, Smelts.Extra, .1f, TEXT("a smelter's power"));
        Chosen(OnTank, Change, Holds.Extra, .25f, TEXT("a tank's gain"));
        Chosen(OnBox, Percent, 100.f * OnBox->GetReading().Share(), .05f, TEXT("a container's fill"));
        Chosen(OnPole, Produced, OnPole->GetReading().Extra, .1f, TEXT("a grid's power produced"));
        Chosen(OnSink, Points, Sinks.Extra, .05f, TEXT("a sink's points"));
        Chosen(OnPipe, Percent, 100.f * OnPipe->GetReading().Extra, .05f, TEXT("a pipe's fill"));

        FHypermonitorsSensorSettings Set = OnSlow->GetSettings();
        Set.Metric = FuelUse;
        OnSlow->Configure(Set);
        OnSlow->Sample(.01f);
        Check(OnSlow->GetReading().Metric == Main && OnSlow->GetReading().Value > 0.f, TEXT("a number a belt doesn't have falls back to its own"));
        Set.Metric = EHypermonitorsMetric(200);
        Set.Face = EHypermonitorsFace(200);
        OnSlow->Configure(Set);
        Check(OnSlow->GetSettings().Metric == Main && OnSlow->GetSettings().Face == EHypermonitorsFace::Reading, TEXT("unknown choices are the usual ones"));

        // A graph goes to the display, and to a screen that lists it.
        Set = OnFast->GetSettings();
        Set.Face = EHypermonitorsFace::Graph;
        OnFast->Configure(Set);
        FHypermonitorsScreenSettings Shown = Screen->GetSettings();
        Screen->Configure(Shown, {OnFast->SessionId, OnSlow->SessionId});
        Check(OnFast->Drawn.Num() >= 2 && OnFast->Drawn == OnFast->GetHistory() && Screen->GetRows().Num() == 2 && Screen->GetRows()[0].History == OnFast->GetHistory() && Screen->GetRows()[1].History.IsEmpty(),
              FString::Printf(TEXT("a graph of %d points, on a screen too"), OnFast->Drawn.Num()));

        FHypermonitorsRow A, B;
        A.Reading = OnSmelter->GetReading();
        A.Reading.Metric = Power;
        A.Reading.Value = 4.f;
        B = A;
        B.Reading.Item = Plate;
        const TArray<FHypermonitorsRow> Sum = HypermonitorsText::Totals({A, B});
        Check(Sum.Num() == 1 && Sum[0].Reading.Value == 8.f && !Sum[0].Reading.Item, FString::Printf(TEXT("power used adds up over what is made: \"%s\""), Sum.Num() ? *HypermonitorsText::Value(Sum[0].Reading).ToString() : TEXT("")));
        A.Reading.Metric = Percent;
        Check(HypermonitorsText::Totals({A, A}).IsEmpty(), TEXT("shares don't add up"));
    }

    // --- Over a save ---
    static constexpr const TCHAR *KeptName = TEXT("Kept belt"), *KeptTitle = TEXT("Kept screen");
    void Keep()
    {
        FHypermonitorsSensorSettings Set;
        Set.Name = KeptName;
        Set.Network = TEXT("Saved");
        Set.AlarmBelow = 5.5f;
        Set.AlarmAbove = 777.f;
        Set.Face = EHypermonitorsFace::Sign;
        OnSlow->Configure(Set);
        FHypermonitorsSensorSettings Fuel = OnBurner->GetSettings();
        Fuel.Name = TEXT("Kept fuel");
        Fuel.Metric = EHypermonitorsMetric::FuelLeft;
        OnBurner->Configure(Fuel);
        FHypermonitorsScreenSettings Shown;
        Shown.Title = KeptTitle;
        Shown.Network = TEXT("Saved");
        Shown.bTotals = true;
        Shown.Layout = EHypermonitorsLayout::Tiles;
        Shown.bAlarmsFirst = false;
        Shown.Sort = EHypermonitorsSort::Type;
        Shown.PerPage = 10;
        Shown.PageSeconds = 1; // too short: 2
        FHypermonitorsTile Big = Tile(EHypermonitorsTile::Sensor, 0, 1, 3, 2, OnSlow->SessionId);
        Big.bOwnLook = true;
        Big.Look = EHypermonitorsFace::Sign;
        Screen->Configure(Shown, {OnSlow->SessionId, OnSmelter->SessionId}, {Tile(EHypermonitorsTile::Heading, 0, 0, 4, 1, 0, TEXT("Kept heading")), Big});
        FHypermonitorsScreenSettings Own;
        Own.Title = KeptTitle;
        Own.Layout = EHypermonitorsLayout::TwoColumns;
        TArray<int32> Ids = {OnSmelter->SessionId, OnSlow->SessionId};
        if (Check(BoxProbe.IsValid(), TEXT("the container's probe is still there")))
            Ids.Add(BoxProbe->SessionId);
        Mod->Arrange(Holder, Own, Ids, {Tile(EHypermonitorsTile::Heading, 0, 0, 4, 1, 0, TEXT("Mine"))});
    }
    void Kept(AHypermonitorsSensor *Sensor)
    {
        const FHypermonitorsSensorSettings &Set = Sensor->GetSettings();
        Check(Set.Network.Equals(TEXT("Saved")) && Set.AlarmBelow == 5.5f && Set.AlarmAbove == 777.f && Sensor->GetMount() == EHypermonitorsMount::Belt && Set.Face == EHypermonitorsFace::Sign, TEXT("loaded: a sensor's settings and mount"));
        Check(Cast<AFGBuildableConveyorBelt>(Sensor->GetTarget()) != nullptr, FString::Printf(TEXT("loaded: attached to %s"), *GetNameSafe(Sensor->GetTarget())));
        for (TActorIterator<AHypermonitorsScreen> It(World); It; ++It)
            if (It->GetSettings().Title.Equals(KeptTitle))
                Screen = *It;
        if (Check(Screen != nullptr, TEXT("loaded: the screen")))
        {
            const FHypermonitorsScreenSettings &Shown = Screen->GetSettings();
            Check(Shown.Network.Equals(TEXT("Saved")) && Shown.bTotals && Shown.Layout == EHypermonitorsLayout::Tiles && !Shown.bAlarmsFirst && !Shown.bAllNetworks && Screen->bStanding, TEXT("loaded: a screen's settings and legs"));
            Check(Shown.Sort == EHypermonitorsSort::Type, TEXT("loaded: a screen's order"));
            Check(Shown.PerPage == 10 && Shown.PageSeconds == 2, FString::Printf(TEXT("loaded: %d a page for %d s (want 10 for 2)"), Shown.PerPage, Shown.PageSeconds));
            const TArray<FHypermonitorsTile> &Tiles = Screen->GetTiles();
            Check(Tiles.Num() == 2 && Tiles[0].Text.Equals(TEXT("Kept heading")) && Tiles[1].Sensor == Sensor && Tiles[1].Id == Sensor->SessionId && Tiles[1].W == 3 && Tiles[1].bOwnLook && Tiles[1].Look == EHypermonitorsFace::Sign,
                  FString::Printf(TEXT("loaded: %d tiles of a board (want 2)"), Tiles.Num()));
            const TArray<FHypermonitorsRow> &Rows = Screen->GetRows();
            Check(Rows.Num() == 2 && Rows[0].Id == Sensor->SessionId && Rows[1].Reading.Kind == EHypermonitorsKind::Machine,
                  FString::Printf(TEXT("loaded: %d picked rows, in order (want 2)"), Rows.Num()));
        }
        World->GetGameState<AFGGameState>()->SetCheatNoPower(true); // nobody feeds the burners now
        for (AHypermonitorsSensor *Each : Mod->GetSensors())
            if (Cast<AFGBuildableResourceSink>(Each->GetTarget()))
                OnSink = Each;
        Check(OnSink != nullptr, TEXT("loaded: a sink's sensor"));
        const auto *Fuel = Mod->GetSensors().FindByPredicate([](const AHypermonitorsSensor *Each) { return Each->GetSettings().Name.Equals(TEXT("Kept fuel")); });
        Check(Fuel && (*Fuel)->GetSettings().Metric == EHypermonitorsMetric::FuelLeft, TEXT("loaded: what a sensor shows"));
        TArray<AHypermonitorsSensor *> Pins;
        FHypermonitorsPins Dash;
        for (TActorIterator<AFGPlayerState> It(World); It && Pins.IsEmpty(); ++It)
        {
            Pins = Mod->PinsOf(*It);
            Dash = *Mod->DashboardOf(*It);
        }
        Check(Pins.Num() == 3 && Pins[1] == Sensor, FString::Printf(TEXT("loaded: %d of a player's pins, in order (want 3)"), Pins.Num()));
        Check(Pins.Num() == 3 && Pins[2]->IsA<AHypermonitorsProbe>() && Pins[2]->IsHidden() && Pins[2]->GetReading().Kind == EHypermonitorsKind::Storage && !Mod->GetSensors().Contains(Pins[2]),
              TEXT("loaded: a building pinned without a sensor"));
        Check(Dash.Settings.Title.Equals(KeptTitle) && Dash.Settings.Layout == EHypermonitorsLayout::TwoColumns && Dash.Tiles.Num() == 1, TEXT("loaded: a dashboard's settings and board"));
        Later(40.f, [this, Sensor] {
            if (OnSink)
                SinkReads(TEXT("loaded: the sink"));
            Near(Sensor, EHypermonitorsKind::Belt, 60.f, .05f, TEXT("loaded: the belt"));
            Finish();
        });
    }

    static void Run(AHypermonitorsSubsystem *On)
    {
        auto *Test = new FHypermonitorsSelfTest{On}; // for as long as the server runs
        for (AHypermonitorsSensor *Sensor : On->GetSensors())
            if (Sensor->GetSettings().Name.Equals(KeptName))
            {
                UE_LOG(LogHypermonitors, Display, TEXT("SELFTEST start on a loaded save, %d sensors"), On->GetSensors().Num());
                return Test->Kept(Sensor);
            }
        UE_LOG(LogHypermonitors, Display, TEXT("SELFTEST start"));
        Test->Texts();
        if (!Test->BuildAll())
            return Test->Finish();
        Test->Screens();
        Test->Rates();
        Test->BuildOthers();
        Test->BuildPorts();
        Test->Probes();
        // Machines average over the last minute or so.
        Test->Later(100.f, [Test] {
            Test->Readings();
            Test->OthersRead();
            Test->Choices();
            Test->Handheld();
            Test->Ports();
            Test->Placing();
            Test->Speed();
            Test->Replace();
        });
    }
};
