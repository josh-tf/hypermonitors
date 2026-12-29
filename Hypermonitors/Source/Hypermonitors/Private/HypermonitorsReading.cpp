// Measuring: what a sensor's target does now. Server only; no text here (docs/design.md, "Rules").
#include "Buildables/FGBuildableCircuitSwitch.h"
#include "Buildables/FGBuildableConveyorBelt.h"
#include "Buildables/FGBuildableDockingStation.h"
#include "Buildables/FGBuildableDroneStation.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableGenerator.h"
#include "Buildables/FGBuildableGeneratorFuel.h"
#include "Buildables/FGBuildableGeneratorGeoThermal.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildablePipeReservoir.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildablePipelineAttachment.h"
#include "Buildables/FGBuildablePortal.h"
#include "Buildables/FGBuildablePortalSatellite.h"
#include "Buildables/FGBuildablePowerPole.h"
#include "Buildables/FGBuildablePowerStorage.h"
#include "Buildables/FGBuildableFrackingExtractor.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableConveyorLift.h"
#include "Buildables/FGBuildableResourceSink.h"
#include "Buildables/FGBuildableRailroadStation.h"
#include "Buildables/FGBuildableStorage.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "FGDroneStationInfo.h"
#include "FGDroneVehicle.h"
#include "FGFactoryConnectionComponent.h"
#include "FGFluidIntegrantInterface.h"
#include "FGInventoryComponent.h"
#include "FGPipeConnectionComponent.h"
#include "FGPowerCircuit.h"
#include "FGPowerConnectionComponent.h"
#include "FGPowerInfoComponent.h"
#include "FGRecipe.h"
#include "FGResourceSinkSubsystem.h"
#include "FGTrainStationIdentifier.h"
#include "HypermonitorsBuildings.h"
#include "Resources/FGExtractableResourceInterface.h"
#include "Resources/FGItemDescriptor.h"
#include "Resources/FGResourceDescriptor.h"
#include "WheeledVehicles/FGDockingStationIdentifier.h"

namespace HypermonitorsWords
{
void CleanLine(FString &Line, int32 Max); // HypermonitorsText.cpp
}
namespace HypermonitorsMeasuring
{
// Fresh counts say nothing yet, so no alarm for this long after a load or a new target.
constexpr float SettleSeconds = 15.f;
constexpr float HistorySeconds = 10.f, ContentSeconds = 15.f;
constexpr int32 HistoryPoints = 60;

/** How far to move towards a new sample to smooth over about Tau seconds. */
float Blend(float Seconds, float Tau) { return 1.f - FMath::Exp(-Seconds / Tau); }

/** The one item in a belt or container, or bMixed. */
void Note(FHypermonitorsReading &Reading, TSubclassOf<UFGItemDescriptor> Item)
{
    if (!Item || Reading.bMixed || Reading.Item == Item)
        return;
    Reading.bMixed = *Reading.Item != nullptr;
    Reading.Item = Reading.bMixed ? TSubclassOf<UFGItemDescriptor>() : Item;
}

/** What a box holds, and could hold. */
void Contents(const UFGInventoryComponent &Box, FHypermonitorsReading &Reading, float &Value, float &Max)
{
    int64 Held = 0, Room = 0;
    TArray<int32> Empty;
    TSubclassOf<UFGItemDescriptor> First;
    FInventoryStack Stack;
    for (int32 Slot = 0; Slot < Box.GetSizeLinear(); ++Slot)
    {
        const bool bStack = Box.GetStackFromIndex(Slot, Stack) && Stack.HasItems();
        if (!bStack)
        {
            Empty.Add(Slot);
            continue;
        }
        const TSubclassOf<UFGItemDescriptor> Class = Stack.Item.GetItemClass();
        if (!First)
            First = Class;
        Note(Reading, Class);
        Held += Stack.NumItems;
        Room += Box.GetSlotSize(Slot, Class);
    }
    // Empty slots count as room for what it holds; an empty container could take anything, so it has no known maximum.
    if (First)
        for (const int32 Slot : Empty)
            Room += Box.GetSlotSize(Slot, First);
    Value = float(Held);
    Max = float(Room);
}

EHypermonitorsStatus StatusOf(const AFGBuildableFactory &Machine)
{
    if (Machine.IsProductionPaused())
        return EHypermonitorsStatus::Paused;
    // The machine's own flag is set in the game's Factory_Tick, which a mod's building may replace (Personnel Teleporters do).
    const UFGPowerInfoComponent *Power = Machine.GetPowerInfo();
    if (Machine.RunsOnPower() && !Machine.HasPower() && !(Power && Power->IsConnected() && Power->HasPower() && !Power->IsFuseTriggered()))
        return EHypermonitorsStatus::NoPower;
    return Machine.IsProducing() ? EHypermonitorsStatus::Running : EHypermonitorsStatus::Idle;
}

/** Truck stations and freight platforms hold what vehicles bring and take. */
bool IsStation(const AFGBuildable &Building) { return Building.IsA<AFGBuildableDockingStation>() || Building.IsA<AFGBuildableTrainPlatformCargo>(); }
bool IsFluidStation(const AFGBuildable &Building)
{
    if (const auto *Trucks = Cast<AFGBuildableDockingStation>(&Building))
        return Trucks->GetDockingStationResourceForm() == EResourceForm::RF_LIQUID || Trucks->GetDockingStationResourceForm() == EResourceForm::RF_GAS;
    const auto *Type = FindFProperty<FEnumProperty>(Building.GetClass(), TEXT("mFreightCargoType")); // protected
    return Type && Type->GetUnderlyingProperty()->GetUnsignedIntPropertyValue(Type->ContainerPtrToValuePtr<void>(&Building)) == uint64(EFreightCargoType::FCT_Liquid);
}
template <class T> EHypermonitorsStatus TransferOf(const T &Station)
{
    const EHypermonitorsStatus Is = StatusOf(Station);
    return Is == EHypermonitorsStatus::Paused || Is == EHypermonitorsStatus::NoPower ? Is
           : !Station.IsLoadUnloading()                                                ? EHypermonitorsStatus::None
           : Station.GetIsInLoadMode()                                                 ? EHypermonitorsStatus::Loading
                                                                                       : EHypermonitorsStatus::Unloading;
}
const UFGInventoryComponent *BoxOf(const AFGBuildable &Building, EHypermonitorsStatus &Status)
{
    if (const auto *Trucks = Cast<AFGBuildableDockingStation>(&Building))
    {
        Status = TransferOf(*Trucks);
        return Trucks->GetInventory();
    }
    if (const auto *Freight = Cast<AFGBuildableTrainPlatformCargo>(&Building))
    {
        Status = TransferOf(*Freight);
        return Freight->GetInventory();
    }
    return const_cast<AFGBuildableStorage *>(CastChecked<AFGBuildableStorage>(&Building))->GetStorageInventory();
}

UFGPowerCircuit *CircuitOf(AFGBuildable *Building)
{
    if (const auto *Pole = Cast<AFGBuildablePowerPole>(Building))
        return Pole->GetPowerCircuit();
    auto *Switch = Cast<AFGBuildableCircuitSwitch>(Building);
    if (!Switch)
        return nullptr;
    const auto *A = Cast<UFGPowerConnectionComponent>(Switch->GetConnection0()), *B = Cast<UFGPowerConnectionComponent>(Switch->GetConnection1());
    UFGPowerCircuit *Circuit = A ? A->GetPowerCircuit() : nullptr;
    return Circuit || !B ? Circuit : B->GetPowerCircuit();
}

/** The belt that brings a building its items, through any lifts in between.
 *  ponytail: only its first connected input, as vanilla sinks have one; a mod's sink with more needs a count per input. */
AFGBuildableConveyorBelt *FeedOf(const AFGBuildable &Building)
{
    TInlineComponentArray<UFGFactoryConnectionComponent *> Ports(&Building);
    for (const UFGFactoryConnectionComponent *Port : Ports)
    {
        if (Port->GetDirection() != EFactoryConnectionDirection::FCD_INPUT)
            continue;
        for (int32 Step = 0; Step < 16 && Port && Port->GetConnection(); ++Step)
        {
            AActor *From = Port->GetConnection()->GetOwner();
            if (auto *Belt = Cast<AFGBuildableConveyorBelt>(From))
                return IsValid(Belt) && !Belt->GetIsDismantled() ? Belt : nullptr;
            const auto *Lift = Cast<AFGBuildableConveyorLift>(From);
            Port = Lift ? Lift->GetConnection0() : nullptr;
        }
    }
    return nullptr;
}

/** Another mod's tank tells what it holds, in m³, if it has this function; found by name, so neither mod needs the other. Hyperstorage's do:
 *  void GetTankReading(float &Content, float &MaxContent, TSubclassOf<UFGItemDescriptor> &Fluid) const */
struct FTankReading
{
    float Content = 0.f, MaxContent = 0.f;
    TSubclassOf<UFGItemDescriptor> Fluid;
};
UFunction *TankFunction(const AFGBuildable &Building)
{
    UFunction *Found = Building.FindFunction(TEXT("GetTankReading"));
    return Found && Found->NumParms == 3 && Found->ParmsSize == sizeof(FTankReading) ? Found : nullptr;
}

/** The same for a building that moves things without a belt or pipe of its own to read, which counts them itself (docs/design.md, "Other mods"):
 *  void GetFlowReading(double &Moved, float &Most, float &Content, float &MaxContent, bool &bFluid, bool &bOff, TSubclassOf<UFGItemDescriptor> &Item) const */
struct FFlowReading
{
    double Moved = 0.; // ever, items or m³; from zero again whenever it likes
    float Most = 0.f;  // a minute; 0: no limit of its own
    float Content = 0.f, MaxContent = 0.f; // MaxContent 0: it holds nothing worth showing
    bool bFluid = false, bOff = false; // bOff: a player turned it off
    TSubclassOf<UFGItemDescriptor> Item; // the last to move
};
/** A Blueprint made from one of the game's classes can't have it, so there its mod has it as a static function, with the building in front, in
 *  a class named <Mod>Readings. */
struct FFlowOfReading
{
    const AFGBuildable *Building = nullptr;
    FFlowReading Flow;
};
UFunction *FlowFunction(const AFGBuildable &Building)
{
    // By class, as every building asks. Game thread only.
    static TMap<TObjectKey<UClass>, TWeakObjectPtr<UFunction>> Known;
    UClass *Class = Building.GetClass();
    if (const TWeakObjectPtr<UFunction> *Has = Known.Find(Class))
        return Has->Get();
    UFunction *Found = Class->FindFunctionByName(TEXT("GetFlowReading"));
    if (Found && (Found->NumParms != 7 || Found->ParmsSize != sizeof(FFlowReading)))
        Found = nullptr;
    FString Mod = Class->GetPackage()->GetName(); // "/Hyperdepot/Build_HyperdepotPort"
    Mod.RemoveFromStart(TEXT("/"));
    if (int32 End = INDEX_NONE; !Found && Mod.FindChar(TEXT('/'), End))
    {
        Mod.LeftInline(End);
        const UClass *Readings = FindObject<UClass>(nullptr, *FString::Printf(TEXT("/Script/%s.%sReadings"), *Mod, *Mod));
        Found = Readings ? Readings->FindFunctionByName(TEXT("GetFlowReadingOf")) : nullptr;
        if (Found && (!Found->HasAnyFunctionFlags(FUNC_Static) || Found->NumParms != 8 || Found->ParmsSize != sizeof(FFlowOfReading)))
            Found = nullptr;
    }
    Known.Add(Class, Found);
    return Found;
}
FFlowReading FlowOf(AFGBuildable &Building)
{
    FFlowOfReading Asked;
    Asked.Building = &Building;
    if (UFunction *Flow = FlowFunction(Building))
    {
        if (Flow->HasAnyFunctionFlags(FUNC_Static))
            Flow->GetOwnerClass()->GetDefaultObject()->ProcessEvent(Flow, &Asked);
        else
            Building.ProcessEvent(Flow, &Asked.Flow);
    }
    return Asked.Flow;
}

/** From its ports: what stands still has nothing on them, nothing to send, no room, or nothing arriving. */
EHypermonitorsStatus WhyNoFlow(const AFGBuildable &Building, const FFlowReading &Says)
{
    bool bIn = false, bOut = false, bConnected = false;
    TInlineComponentArray<UFGFactoryConnectionComponent *> Belts(&Building);
    for (const UFGFactoryConnectionComponent *Port : Belts)
    {
        bIn |= Port->GetDirection() == EFactoryConnectionDirection::FCD_INPUT;
        bOut |= Port->GetDirection() == EFactoryConnectionDirection::FCD_OUTPUT;
        bConnected |= Port->IsConnected();
    }
    TInlineComponentArray<UFGPipeConnectionComponent *> Pipes(&Building);
    for (const UFGPipeConnectionComponent *Port : Pipes)
    {
        bIn |= Port->GetPipeConnectionType() == EPipeConnectionType::PCT_CONSUMER;
        bOut |= Port->GetPipeConnectionType() == EPipeConnectionType::PCT_PRODUCER;
        bConnected |= Port->IsConnected();
    }
    if (bIn == bOut) // none, or both: a guess
        return EHypermonitorsStatus::Idle;
    const bool bHolds = Says.MaxContent > 0.f;
    if (bOut && !bHolds && !Says.Item)
        return EHypermonitorsStatus::NothingChosen;
    if (!bConnected)
        return EHypermonitorsStatus::NotConnected;
    return (bOut && !bHolds) || (bHolds && Says.Content >= Says.MaxContent * .95f) ? EHypermonitorsStatus::Full : EHypermonitorsStatus::NoInput;
}

/** An idle maker with power lacks a recipe or an ingredient; with those, only a full output stops it. */
EHypermonitorsStatus WhyIdle(const AFGBuildableFactory &Machine)
{
    const auto *Maker = Cast<AFGBuildableManufacturer>(&Machine);
    if (!Maker)
        // A resource well's extractor also stands still while its well has no pressure.
        return Machine.IsA<AFGBuildableResourceExtractor>() && !Machine.IsA<AFGBuildableFrackingExtractor>() ? EHypermonitorsStatus::Full : EHypermonitorsStatus::Idle;
    if (!Maker->GetCurrentRecipe())
        return EHypermonitorsStatus::NothingChosen;
    const UFGInventoryComponent *Held = Maker->GetInputInventory();
    for (const FItemAmount &Each : UFGRecipe::GetIngredients(&Machine, Maker->GetCurrentRecipe()))
        if (!Held || Held->GetNumItems(Each.ItemClass) < Each.Amount)
            return EHypermonitorsStatus::NoInput;
    return EHypermonitorsStatus::Full;
}

/** Not another mod's that is made from one, which is never warmed up. */
bool IsGamePortal(const AFGBuildable &Building) { return Building.IsA<AFGBuildablePortal>() || Building.IsA<AFGBuildablePortalSatellite>(); }

/** What its player calls it, and the route or network it is on, of any building of another mod that has it:
 *  void GetMonitorLabel(FText &Name, FText &Route) const */
struct FMonitorLabel
{
    FText Name, Route;
};
void Label(AFGBuildable &Building, FHypermonitorsReading &Reading)
{
    const auto Name = [&Reading](const FText &Text) {
        Reading.Title = Text.ToString();
        HypermonitorsWords::CleanLine(Reading.Title, FHypermonitorsSensorSettings::MaxName);
    };
    // Rows go 50 to a message. Only a route too long to show loses its translation.
    const auto Short = [](FText &Text) {
        constexpr int32 MaxRoute = 120;
        FString Line = Text.ToString();
        if (Line.Len() <= MaxRoute)
            return;
        HypermonitorsWords::CleanLine(Line, MaxRoute);
        Text = FText::FromString(Line);
    };
    // The game's own that players name.
    FText Own;
    if (const auto *Trains = Cast<AFGBuildableRailroadStation>(&Building); Trains && Trains->GetStationIdentifier())
        Own = Trains->GetStationIdentifier()->GetStationName();
    else if (const auto *Trucks = Cast<AFGBuildableDockingStation>(&Building); Trucks && Trucks->GetStationIdentifier())
        Own = Trucks->GetStationIdentifier()->GetStationName();
    else if (const auto *Portal = Cast<AFGBuildablePortalBase>(&Building); Portal && IsGamePortal(Building))
    {
        Own = Portal->GetPortalName();
        if (const AFGBuildablePortalBase *Linked = Portal->GetLinkedPortal())
        {
            FString Route = Linked->GetPortalName().ToString();
            HypermonitorsWords::CleanLine(Route, FHypermonitorsSensorSettings::MaxName);
            Reading.Route = FText::FromString(Route);
        }
    }
    Name(Own);
    // And the icon of its network: void GetMonitorIcon(FPersistentGlobalIconId &Icon) const
    if (UFunction *Icon = Building.FindFunction(TEXT("GetMonitorIcon")); Icon && Icon->NumParms == 1 && Icon->ParmsSize == sizeof(FPersistentGlobalIconId))
        Building.ProcessEvent(Icon, &Reading.Icon);
    UFunction *Found = Building.FindFunction(TEXT("GetMonitorLabel"));
    if (!Found || Found->NumParms != 2 || Found->ParmsSize != sizeof(FMonitorLabel))
        return;
    FMonitorLabel Says;
    Building.ProcessEvent(Found, &Says);
    Name(Says.Name);
    Reading.Route = Says.Route;
    Short(Reading.Route);
}
} // namespace HypermonitorsMeasuring

bool FHypermonitorsReading::DiffersFrom(const FHypermonitorsReading &Other) const
{
    const auto Moved = [](float A, float B) {
        const float By = FMath::Abs(A - B);
        return By > 0.05f && By > 0.005f * FMath::Max(FMath::Abs(A), FMath::Abs(B));
    };
    return Kind != Other.Kind || Status != Other.Status || Alarm != Other.Alarm || Item != Other.Item || bMixed != Other.bMixed || Target != Other.Target ||
           Metric != Other.Metric || Moved(Base, Other.Base) || Moved(BaseMax, Other.BaseMax) || Moved(Away, Other.Away) || !Place.Equals(Other.Place) || bFluid != Other.bFluid ||
           Icon.IconID != Other.Icon.IconID || Icon.IconLibrary != Other.Icon.IconLibrary || !Title.Equals(Other.Title) || !Route.ToString().Equals(Other.Route.ToString()) ||
           Moved(Value, Other.Value) || Moved(Max, Other.Max) || Moved(Extra, Other.Extra) || FMath::Abs(Coupons - Other.Coupons) > 0.005f * FMath::Max(1.f, Coupons);
}

bool FHypermonitorsRow::DiffersFrom(const FHypermonitorsRow &Other) const
{
    return Id != Other.Id || !Name.Equals(Other.Name) || !Network.Equals(Other.Network) || Face != Other.Face || History != Other.History || Reading.DiffersFrom(Other.Reading);
}

bool FHypermonitorsRow::Differ(const TArray<FHypermonitorsRow> &A, const TArray<FHypermonitorsRow> &B)
{
    bool bDiffer = A.Num() != B.Num();
    for (int32 Index = 0; !bDiffer && Index < A.Num(); ++Index)
        bDiffer = A[Index].DiffersFrom(B[Index]);
    return bDiffer;
}

void FHypermonitorsRow::Settle(TArray<FHypermonitorsRow> &Now, const TArray<FHypermonitorsRow> &Old)
{
    for (int32 Index = 0; Index < FMath::Min(Now.Num(), Old.Num()); ++Index)
        if (!Now[Index].DiffersFrom(Old[Index]))
            Now[Index] = Old[Index];
}

bool FHypermonitorsScan::DiffersFrom(const FHypermonitorsScan &Other) const
{
    bool bDiffers = Building != Other.Building || bScreen != Other.bScreen || bMeasuring != Other.bMeasuring || bPinned != Other.bPinned || bFull != Other.bFull || More.Num() != Other.More.Num() ||
                    Row.DiffersFrom(Other.Row) || !Screen.Title.Equals(Other.Screen.Title) || !Screen.Network.Equals(Other.Screen.Network) || Screen.bAllNetworks != Other.Screen.bAllNetworks ||
                    FHypermonitorsRow::Differ(Listed, Other.Listed);
    for (int32 Index = 0; !bDiffers && Index < More.Num(); ++Index)
        bDiffers = More[Index].DiffersFrom(Other.More[Index]);
    return bDiffers;
}

bool FHypermonitorsReading::IsFluid() const
{
    const EResourceForm Form = Item ? UFGItemDescriptor::GetForm(Item) : EResourceForm::RF_INVALID;
    return bFluid || Form == EResourceForm::RF_LIQUID || Form == EResourceForm::RF_GAS;
}

EHypermonitorsKind AHypermonitorsSensor::KindOf(const AFGBuildable *Building)
{
    if (!Building)
        return EHypermonitorsKind::None;
    if (Building->IsA<AFGBuildableConveyorBelt>())
        return EHypermonitorsKind::Belt;
    if (Building->IsA<AFGBuildablePipeline>() || Building->IsA<AFGBuildablePipelineAttachment>())
        return EHypermonitorsKind::Pipe;
    if (HypermonitorsMeasuring::FlowFunction(*Building)) // before what it is made from: a Hyper Uploader is a container too
        return EHypermonitorsKind::Flow;
    if (Building->IsA<AFGBuildablePipeReservoir>())
        return EHypermonitorsKind::Tank;
    if (Building->IsA<AFGBuildableManufacturer>() || Building->IsA<AFGBuildableResourceExtractor>())
        return EHypermonitorsKind::Machine;
    if (Building->IsA<AFGBuildableGenerator>())
        return EHypermonitorsKind::Generator;
    if (Building->IsA<AFGBuildablePowerStorage>())
        return EHypermonitorsKind::PowerStorage;
    if (Building->IsA<AFGBuildableStorage>())
        return EHypermonitorsKind::Storage;
    if (Building->IsA<AFGBuildablePowerPole>() || Building->IsA<AFGBuildableCircuitSwitch>())
        return EHypermonitorsKind::Grid;
    if (Building->IsA<AFGBuildableResourceSink>())
        return EHypermonitorsKind::Sink;
    if (Building->IsA<AFGBuildableDroneStation>())
        return EHypermonitorsKind::DronePort;
    if (HypermonitorsMeasuring::TankFunction(*Building))
        return EHypermonitorsKind::Tank;
    if (HypermonitorsMeasuring::IsStation(*Building))
        return HypermonitorsMeasuring::IsFluidStation(*Building) ? EHypermonitorsKind::Tank : EHypermonitorsKind::Storage;
    const auto *Factory = Cast<AFGBuildableFactory>(Building);
    return Factory && Factory->RunsOnPower() ? EHypermonitorsKind::Consumer : EHypermonitorsKind::None;
}

// The game counts the last minute in sections (2 s, or longer on odd belt speeds), the newest at mCurrentDataIndex and still
// filling. This walks back from it until there is enough for a steady number, so it follows a change in 10 to 15 s where the
// game's own minute-long average takes the whole minute.
// ponytail: a Flux belt at an odd typed speed can have sections of up to a minute, and then answers as slowly.
float AHypermonitorsSensor::BeltRate()
{
    const int32 Num = mMonitorData.Num();
    const float Last = FMath::Max(SmoothedFlow, 0.f), Section = GetTimePerAverageSection();
    float Time = 0.f, FullTime = 0.f, AllTime = 0.f, Gap = 0.f, Dry = 0.f, LongestGap = 0.f;
    int32 Items = 0, FullItems = 0, AllItems = 0, Used = 0, Gaps = 0;
    bool bEnough = false, bWhole = true;
    for (int32 Back = 0; Back < Num; ++Back)
    {
        const FItemMonitorData &Data = mMonitorData[((mCurrentDataIndex - Back) % Num + Num) % Num];
        if (Data.UpdateTime <= 0.f && Back > 0)
        {
            bWhole = false; // not reached yet
            break;
        }
        if (Data.NumItems <= 0)
            Gap += Data.UpdateTime;
        else
        {
            if (AllItems == 0)
                Dry = Gap;
            else if (Gap > 0.f)
            {
                LongestGap = FMath::Max(LongestGap, Gap);
                ++Gaps;
            }
            Gap = 0.f;
        }
        AllTime += Data.UpdateTime;
        AllItems += Data.NumItems;
        if (Back == 0 && Section <= 5.f)
            continue;
        FullTime += Data.UpdateTime;
        FullItems += Data.NumItems;
        if (!bEnough)
        {
            Time += Data.UpdateTime;
            Items += Data.NumItems;
            bEnough = ++Used >= 3 && Time >= 10.f && Items >= 30;
        }
    }
    // Just reset: the belt was rebuilt. Hold what it was, until there is something to go on.
    if (AllTime < (Last > 0.f ? 10.f : 3.f))
        return Last;
    if (AllItems == 0)
        return SmoothedFlow = 0.f;
    if (!bWhole)
    {
        // The wait for the very first item is no part of the rate.
        AllTime -= Gap;
        FullTime -= Gap;
        Time -= bEnough ? 0.f : Gap;
    }
    if (FullItems == 0)
        Time = AllTime, Items = AllItems;
    else if (Gaps >= 2) // comes in bursts, so only the whole minute is fair
        Time = FullTime, Items = FullItems;
    if (Time < 2.f)
        return Last;
    const float PerSecond = Items / Time;
    // Several items overdue, and not just between two bursts: it has stopped.
    if (Dry >= 1.f && Dry * PerSecond >= 4.f && Dry > 2.f * LongestGap)
        return SmoothedFlow = 0.f;
    // One item more or less in the window is not a change.
    const float Rate = PerSecond * 60.f, Noise = Last * FMath::Max(0.04f, 1.2f / FMath::Max(Items, 1));
    return SmoothedFlow = FMath::Abs(Rate - Last) < Noise ? FMath::Lerp(Last, Rate, 0.1f) : Rate;
}

float AHypermonitorsSensor::DutyOf(const AFGBuildableFactory &Machine, float Seconds)
{
    const float NowProduced = Machine.mCurrentProductivityMeasurementProduceDuration, NowMeasured = Machine.mCurrentProductivityMeasurementDuration;
    const bool bRestarted = NowMeasured < Measured; // the game starts over every few minutes
    const float Productive = bRestarted ? NowProduced : NowProduced - Produced, Passed = bRestarted ? NowMeasured : NowMeasured - Measured;
    Produced = NowProduced;
    Measured = NowMeasured;
    if (Duty < 0.f)
        return Duty = Machine.GetProductivity() > 0.f ? Machine.GetProductivity() : Machine.IsProducing() ? 1.f : 0.f;
    const float Now = Passed > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(Productive / Passed, 0.f, 1.f) : Machine.IsProducing() ? 1.f : 0.f;
    return Duty = FMath::Lerp(Duty, Now, HypermonitorsMeasuring::Blend(Seconds, 20.f));
}

float AHypermonitorsSensor::NetChangeOf(float Content, float Seconds)
{
    ContentTimer += Seconds;
    if (LastContent < 0.f || ContentTimer >= HypermonitorsMeasuring::ContentSeconds)
    {
        NetChange = LastContent < 0.f ? 0.f : (Content - LastContent) * 60.f / ContentTimer;
        LastContent = Content;
        ContentTimer = 0.f;
    }
    return NetChange;
}

void AHypermonitorsSensor::MeasureBelt(FHypermonitorsReading &Now, AFGBuildableConveyorBelt &Belt)
{
    using namespace HypermonitorsMeasuring;
    Now.Max = Belt.GetSpeed() / 2.f; // cm/s, an item every 120 cm
    Now.Value = FMath::Min(BeltRate(), Now.Max);
    if (Now.Value >= 10.f)
        Now.Value = FMath::RoundToFloat(Now.Value);
    TArray<FConveyorBeltItem *> Items;
    Belt.GetConveyorBeltItems(Items);
    for (const FConveyorBeltItem *Item : Items)
        if (Item)
            Note(Now, Item->Item.GetItemClass());
    // A sparse belt is empty between two items.
    if (!Now.Item && !Now.bMixed && Now.Value > 0.f)
    {
        Now.Item = Reading.Item;
        Now.bMixed = Reading.bMixed;
    }
}

void AHypermonitorsSensor::MeasureSink(FHypermonitorsReading &Now, AFGBuildableFactory &Sink)
{
    AFGBuildableConveyorBelt *Belt = HypermonitorsMeasuring::FeedOf(Sink);
    if (mConveyorBase != Belt)
    {
        if (IsValid(mConveyorBase))
            Enlist(mConveyorBase, false);
        mConveyorBase = nullptr;
        mSnappedSplineBuildable = nullptr;
        if (Belt)
        {
            SetSnappedSplineBuildable(Belt);
            InitializeOffset(true);
            mOffsetAlongConveyor = Belt->GetLength() / 2.f; // nothing passes the end nearest to the sink
            Enlist(Belt, true);
        }
    }
    Now.Status = HypermonitorsMeasuring::StatusOf(Sink);
    if (!Belt)
        SmoothedFlow = -1.f;
    else
        MeasureBelt(Now, *Belt);
    // Its own "producing" only runs out while a player is near.
    if (Now.Status == EHypermonitorsStatus::Running || Now.Status == EHypermonitorsStatus::Idle)
        Now.Status = Now.Value > 0.f ? EHypermonitorsStatus::Running : EHypermonitorsStatus::Idle;
    else
        Now.Value = 0.f;
    AFGResourceSinkSubsystem *Points = AFGResourceSinkSubsystem::Get(GetWorld());
    if (!Belt || !Points)
        return;
    TArray<FConveyorBeltItem *> Items;
    Belt->GetConveyorBeltItems(Items);
    TMap<TSubclassOf<UFGItemDescriptor>, int32> Counts;
    int32 Total = 0;
    for (const FConveyorBeltItem *Item : Items)
        if (Item && Item->Item.GetItemClass())
        {
            ++Counts.FindOrAdd(Item->Item.GetItemClass());
            ++Total;
        }
    if (Total) // a sparse belt is empty between two items
        PointsEach = CouponsEach = 0.f;
    for (const auto &[Item, Count] : Counts)
    {
        int32 Each = 0;
        EResourceSinkTrack Track = EResourceSinkTrack::RST_Default;
        if (!Points->FindResourceSinkPointsForItem(Item, Each, Track))
            continue;
        const float Share = float(Each) * Count / Total, Progress = Points->GetProgressionTowardsNextCoupon(Track);
        const float Price = Progress < 1.f ? float(Points->GetNumPointsToNextCoupon(Track)) / (1.f - Progress) : 0.f;
        PointsEach += Share;
        CouponsEach += Price > 0.f ? Share / Price : 0.f;
    }
    Now.Extra = Now.Value * PointsEach;
    Now.Coupons = Now.Value * CouponsEach;
}

void AHypermonitorsSensor::MeasurePort(FHypermonitorsReading &Now, AFGBuildableDroneStation &Port, float Seconds)
{
    PortClock += Seconds;
    // A drone's cargo changes only at a port, so the difference since the last look is what it left or took here. It is docked for
    // seconds before and after, however fast it unloads. One more look after it left, for the last moment.
    // ponytail: the same item unloaded and loaded again between two looks counts as the difference.
    const auto CargoOf = [](const AFGDroneVehicle &Drone) {
        TMap<TSubclassOf<UFGItemDescriptor>, int32> Out;
        FInventoryStack Stack;
        if (const UFGInventoryComponent *Box = Drone.GetStorageInventory())
            for (int32 Slot = 0; Slot < Box->GetSizeLinear(); ++Slot)
                if (Box->GetStackFromIndex(Slot, Stack) && Stack.HasItems())
                    Out.FindOrAdd(Stack.Item.GetItemClass()) += Stack.NumItems;
        return Out;
    };
    if (const AFGDroneVehicle *Drone = Visitor.Get())
    {
        TMap<TSubclassOf<UFGItemDescriptor>, int32> Cargo = CargoOf(*Drone);
        const auto Compare = [this](const auto &A, const auto &B, bool bBoth) {
            for (const auto &[Item, Count] : A)
                if (const int32 *Other = B.Find(Item); (bBoth || !Other) && Count != (Other ? *Other : 0))
                {
                    if (!Moved)
                        Carried.Reset();
                    Moved += FMath::Abs(Count - (Other ? *Other : 0));
                    Carried.Add(Item);
                }
        };
        Compare(Cargo, VisitorCargo, true);
        Compare(VisitorCargo, Cargo, false);
        VisitorCargo = MoveTemp(Cargo);
    }
    if (AFGDroneVehicle *Docked = Port.GetDockedDrone(); Docked != Visitor.Get())
    {
        if (Moved)
        {
            Visits.Add({PortClock, Moved});
            if (Visits.Num() > 8)
                Visits.RemoveAt(0);
        }
        Moved = 0;
        Visitor = Docked;
        VisitorCargo = Docked ? CargoOf(*Docked) : TMap<TSubclassOf<UFGItemDescriptor>, int32>();
    }
    for (const TSubclassOf<UFGItemDescriptor> &Item : Carried)
        HypermonitorsMeasuring::Note(Now, Item);

    const AFGDroneStationInfo *Info = Port.GetInfo();
    if (Visits.Num() >= 2)
    {
        float Items = 0.f, Longest = 0.f;
        for (int32 At = 1; At < Visits.Num(); ++At)
        {
            Items += Visits[At].Items;
            Longest = FMath::Max(Longest, Visits[At].At - Visits[At - 1].At);
        }
        // Overdue drones bring it down, and after three times the longest wait it has stopped.
        const float Since = PortClock - Visits.Last().At, Time = Visits.Last().At - Visits[0].At + FMath::Max(0.f, Since - Longest);
        Now.Value = Since > 3.f * Longest ? 0.f : FMath::RoundToFloat(Items * 60.f / FMath::Max(1.f, Time));
    }
    else if (Info && PortClock < 600.f) // not seen two visits yet: what the game remembers, which it also saves
        Now.Value = FMath::RoundToFloat(Info->GetAverageTotalIncomingItemRate() + Info->GetAverageTotalOutgoingItemRate());

    Now.Status = HypermonitorsMeasuring::StatusOf(Port);
    const AFGDroneVehicle *Drone = Port.GetStationDrone();
    const bool bOff = Now.Status == EHypermonitorsStatus::Paused || Now.Status == EHypermonitorsStatus::NoPower;
    if (!Drone || !Info)
    {
        // Only others' drones come here.
        if (!bOff)
            Now.Status = Port.GetItemTransferringStage() == EItemTransferringStage::ITS_UNLOAD ? EHypermonitorsStatus::Unloading
                         : Port.GetItemTransferringStage() == EItemTransferringStage::ITS_LOAD ? EHypermonitorsStatus::Loading
                         : Now.Value > 0.f                                                     ? EHypermonitorsStatus::Running
                                                                                               : EHypermonitorsStatus::Idle;
        return;
    }
    Now.Extra = FMath::RoundToFloat(Info->GetAverageRoundTripTime());
    const AFGBuildableDroneStation *At = Drone->GetDockedStation();
    EHypermonitorsStatus Doing = EHypermonitorsStatus::Docked;
    switch (Info->GetDroneStatus())
    {
    case EDroneStatus::EDS_LOADING:
        Doing = EHypermonitorsStatus::Loading;
        break;
    case EDroneStatus::EDS_UNLOADING:
        Doing = EHypermonitorsStatus::Unloading;
        break;
    case EDroneStatus::EDS_TAKEOFF:
    case EDroneStatus::EDS_EN_ROUTE:
    case EDroneStatus::EDS_DOCKING:
        Doing = EHypermonitorsStatus::Flying;
        At = Drone->GetCurrentDestinationStation();
        if (At) // in steps, so a drone far away isn't sent anew all the time
        {
            const float Metres = FVector::Dist2D(Drone->GetActorLocation(), At->GetActorLocation()) / 100.f, Step = Metres < 1000.f ? 10.f : 100.f;
            Now.Away = FMath::RoundToFloat(Metres / Step) * Step;
        }
        break;
    case EDroneStatus::EDS_NOT_ENOUGH_FUEL:
        Doing = EHypermonitorsStatus::NoFuel;
        break;
    case EDroneStatus::EDS_CANNOT_UNLOAD:
        Doing = EHypermonitorsStatus::Blocked;
        break;
    default:
        break;
    }
    if (!bOff) // a drone in the air says more than its port, but one that can't leave does not
        Now.Status = Doing;
    if (At && At != &Port && At->GetInfo())
        Now.Place = At->GetInfo()->GetBuildingTag_Implementation().Left(FHypermonitorsSensorSettings::MaxName);
}

float AHypermonitorsSensor::FlowRate(double Total, bool bFluid, float Seconds)
{
    FlowClock += Seconds;
    if (Flowed.Num() && Total < Flowed.Last().Total)
        Flowed.Reset(); // it counts from zero again
    if (Flowed.IsEmpty() || FlowClock - Flowed.Last().At >= 1.f)
        Flowed.Add({FlowClock, Total});
    while (Flowed.Num() > 2 && FlowClock - Flowed[0].At > 60.f)
        Flowed.RemoveAt(0);
    // Back from now until there is enough for a steady number, as BeltRate does: 10 s, or up to a minute for a trickle.
    const FFlowPoint *From = nullptr;
    float Gap = 0.f, Dry = 0.f, LongestGap = 0.f, LaterAt = FlowClock;
    double Later = Total;
    bool bMoved = false;
    for (int32 Index = Flowed.Num() - 1; Index >= 0; --Index)
    {
        const FFlowPoint &Point = Flowed[Index];
        if (Point.Total >= Later)
            Gap += LaterAt - Point.At;
        else
        {
            if (bMoved)
                LongestGap = FMath::Max(LongestGap, Gap);
            else
                Dry = Gap;
            bMoved = true;
            Gap = 0.f;
        }
        Later = Point.Total;
        LaterAt = Point.At;
        if (!From && FlowClock - Point.At >= 10.f && (bFluid || Total - Point.Total >= 30.))
            From = &Point;
    }
    const float Last = FMath::Max(SmoothedFlow, 0.f);
    if (FlowClock - Flowed[0].At < 3.f)
        return Last;
    if (!bMoved)
        return SmoothedFlow = 0.f;
    float Time = From ? FlowClock - From->At : 0.f;
    if (!From || LongestGap >= 3.f) // a trickle, or bursts: only the whole minute is fair, without the wait for the first
    {
        From = &Flowed[0];
        Time = FlowClock - From->At;
        if (Time < 55.f)
            Time -= Gap;
    }
    const float PerSecond = float((Total - From->Total) / FMath::Max(1.f, Time));
    // Overdue, and not just between two bursts: it has stopped.
    if (Dry >= 3.f && Dry > 2.f * LongestGap && (bFluid || Dry * PerSecond >= 4.f))
        return SmoothedFlow = 0.f;
    // One item more or less is not a change.
    const float Rate = PerSecond * 60.f, Noise = Last * FMath::Max(0.03f, bFluid ? 0.f : float(1.2 / (Total - From->Total)));
    return SmoothedFlow = FMath::Abs(Rate - Last) < Noise ? FMath::Lerp(Last, Rate, 0.1f) : Rate;
}

float AHypermonitorsSensor::SteadyRate(float Rate, float Most)
{
    if (Most > 0.f && Rate >= Most * .99f)
        return Most;
    if (Rate < 10.f)
        return Rate;
    const float Step = Rate < 10000.f ? 1.f : FMath::Pow(10.f, FMath::FloorToFloat(FMath::LogX(10.f, Rate)) - 2.f);
    return FMath::RoundToFloat(Rate / Step) * Step;
}

void AHypermonitorsSensor::MeasureFlow(FHypermonitorsReading &Now, AFGBuildable &Building, float Seconds)
{
    const HypermonitorsMeasuring::FFlowReading Says = HypermonitorsMeasuring::FlowOf(Building);
    Now.bFluid = Says.bFluid;
    Now.Max = FMath::Max(Says.Most, 0.f);
    Now.Value = FMath::IsFinite(Says.Moved) ? FlowRate(Says.Moved, Says.bFluid, Seconds) : 0.f;
    Now.Value = SteadyRate(Now.Value, Now.Max);
    // ponytail: it names only the last item, so a mix shows once two samples differ, and for 15 s after.
    if (Says.Item && Says.Item != FlowItem)
    {
        if (FlowItem)
            FlowChanged = FlowClock;
        FlowItem = Says.Item;
    }
    Now.bMixed = FlowChanged >= 0.f && FlowClock - FlowChanged < 15.f;
    Now.Item = Now.bMixed ? TSubclassOf<UFGItemDescriptor>() : Says.Item;
    // In steps, or a buffer that comes and goes would be sent all the time.
    Now.Extra = Says.MaxContent > 0.f ? FMath::RoundToFloat(FMath::Clamp(Says.Content / Says.MaxContent, 0.f, 1.f) * 20.f) / 20.f : -1.f;
    Now.Status = Says.bOff ? EHypermonitorsStatus::Paused : Now.Value > 0.f ? EHypermonitorsStatus::Running : HypermonitorsMeasuring::WhyNoFlow(Building, Says);
    // A new monitor has seen nothing move yet, which is no reason to blame a port: a slow flow takes up to a minute to show.
    const float Watched = Flowed.Num() ? FlowClock - Flowed[0].At : 0.f;
    const bool bJudged = Watched >= 55.f || (Watched >= 3.f && Flowed.Last().Total > Flowed[0].Total);
    if (!bJudged && (Now.Status == EHypermonitorsStatus::Full || Now.Status == EHypermonitorsStatus::NoInput || Now.Status == EHypermonitorsStatus::Idle))
        Now.Status = EHypermonitorsStatus::None;
}

TArray<EHypermonitorsMetric> AHypermonitorsSensor::MetricsOf(const FHypermonitorsReading &Reading)
{
    using enum EHypermonitorsMetric;
    switch (Reading.Kind)
    {
    case EHypermonitorsKind::Belt:
    case EHypermonitorsKind::Pipe:
        return {Main, Percent};
    case EHypermonitorsKind::Machine:
        return {Main, Percent, Power};
    case EHypermonitorsKind::Generator:
        return Reading.Target && Reading.Target->IsChildOf<AFGBuildableGeneratorFuel>() ? TArray<EHypermonitorsMetric>{Main, Percent, FuelUse, FuelLeft} : TArray<EHypermonitorsMetric>{Main, Percent};
    case EHypermonitorsKind::Storage:
    case EHypermonitorsKind::Tank:
    case EHypermonitorsKind::PowerStorage:
        return {Main, Percent, Change};
    case EHypermonitorsKind::Grid:
        return {Main, Produced, Percent};
    case EHypermonitorsKind::Consumer:
        return {Main, Power};
    case EHypermonitorsKind::Sink:
        return {Main, Points, Coupons};
    case EHypermonitorsKind::DronePort:
        return {Main, Stock, RoundTrip, Distance};
    case EHypermonitorsKind::Flow:
        return Reading.Extra >= 0.f ? TArray<EHypermonitorsMetric>{Main, Stock} : TArray<EHypermonitorsMetric>{Main};
    default:
        return {Main};
    }
}

TArray<FHypermonitorsReading> AHypermonitorsSensor::Others() const
{
    TArray<FHypermonitorsReading> Out;
    for (const EHypermonitorsMetric Each : MetricsOf(Reading))
        if (Each != Reading.Metric)
            Choose(Out.Add_GetRef(Reading.Main()), Each);
    return Out;
}

void AHypermonitorsSensor::Choose(FHypermonitorsReading &Now, EHypermonitorsMetric Metric) const
{
    using enum EHypermonitorsMetric;
    Now.Base = Now.Value;
    Now.BaseMax = Now.Max;
    Now.Metric = MetricsOf(Now).Contains(Metric) ? Metric : Main;
    if (Now.Metric == Main)
        return;
    const auto *Burner = Cast<AFGBuildableGeneratorFuel>(Target);
    if (Burner && !Now.Item && (Now.Metric == FuelUse || Now.Metric == FuelLeft)) // run dry: it still burns m³
        if (const auto Fuels = Burner->GetDefaultFuelClasses(); Fuels.Num())
            if (UClass *Fuel = Fuels[0].LoadSynchronous(); Fuel && UFGItemDescriptor::GetForm(Fuel) != EResourceForm::RF_SOLID)
                Now.Item = Fuel;
    const float Litres = Now.IsFluid() ? .001f : 1.f; // fluids are counted in litres
    float Value = 0.f, Max = 0.f;
    switch (Now.Metric)
    {
    case Percent:
        Value = 100.f * (Now.Kind == EHypermonitorsKind::Pipe ? Now.Extra : FMath::Max(0.f, Now.Share()));
        Max = 100.f;
        break;
    case Power:
        Value = Now.Extra;
        Max = Cast<AFGBuildableFactory>(Target) ? CastChecked<AFGBuildableFactory>(Target)->GetProducingPowerConsumption() : 0.f;
        break;
    case Change:
    case Points:
    case RoundTrip:
        Value = Now.Extra;
        break;
    case Produced:
        Value = Now.Extra;
        Max = Now.BaseMax;
        break;
    case Coupons:
        Value = Now.Coupons;
        break;
    case Distance:
        Value = Now.Away;
        break;
    case FuelUse: // MW is MJ a second, and a fuel's energy is in MJ
        if (const float Energy = Now.Item ? UFGItemDescriptor::GetEnergyValue(Now.Item) : 0.f; Energy > 0.f)
        {
            Value = Now.Base * 60.f / Energy * Litres;
            Max = Now.BaseMax * 60.f / Energy * Litres;
        }
        break;
    case FuelLeft:
        if (const UFGInventoryComponent *Fuel = Burner ? Burner->GetFuelInventory() : nullptr)
        {
            const int32 Slot = Burner->GetFuelInventoryIndex(); // another has a coal or nuclear plant's water
            FInventoryStack Held;
            if (Fuel->GetStackFromIndex(Slot, Held) && Held.HasItems())
            {
                Now.Item = Held.Item.GetItemClass(); // between two loads, or with the grid off, it burns nothing
                Value = Held.NumItems;
            }
            Max = Now.Item ? Fuel->GetSlotSize(Slot, Now.Item) : 0.f;
            const float Each = Now.IsFluid() ? .001f : 1.f;
            Value *= Each;
            Max *= Each;
        }
        break;
    case Stock:
        if (Now.Kind == EHypermonitorsKind::Flow && Target)
        {
            const HypermonitorsMeasuring::FFlowReading Says = HypermonitorsMeasuring::FlowOf(*Target);
            Value = Says.Content;
            Max = Says.MaxContent;
            break;
        }
        if (const auto *Port = Cast<AFGBuildableDroneStation>(Target); Port && Port->GetOutputInventory())
        {
            Now.Item = nullptr;
            Now.bMixed = false;
            HypermonitorsMeasuring::Contents(*Port->GetOutputInventory(), Now, Value, Max);
        }
        break;
    default:
        break;
    }
    Now.Value = Value;
    Now.Max = Max;
}

FHypermonitorsReading AHypermonitorsSensor::Measure(float Seconds)
{
    using namespace HypermonitorsMeasuring;
    FHypermonitorsReading Now;
    AFGBuildable *Building = Target;
    Now.Kind = KindOf(Building);
    if (Now.Kind == EHypermonitorsKind::None)
        return Now;
    Now.Target = Building->GetClass();
    const auto *Factory = Cast<AFGBuildableFactory>(Building);
    const UFGPowerInfoComponent *Power = Factory ? Factory->GetPowerInfo() : nullptr;
    switch (Now.Kind)
    {
    case EHypermonitorsKind::Belt:
    {
        auto *Belt = CastChecked<AFGBuildableConveyorBelt>(Building);
        MeasureBelt(Now, *Belt);
        break;
    }
    case EHypermonitorsKind::Pipe:
    case EHypermonitorsKind::Tank:
    {
        if (UFunction *Tank = TankFunction(*Building))
        {
            FTankReading Holds;
            Building->ProcessEvent(Tank, &Holds);
            Now.Value = Holds.Content;
            Now.Max = Holds.MaxContent;
            Now.Item = Holds.Fluid; // none: empty, or rooms with different ones
            Now.Extra = FMath::RoundToFloat(NetChangeOf(Holds.Content, Seconds) * 10.f) / 10.f;
            break;
        }
        if (IsStation(*Building))
        {
            if (const UFGInventoryComponent *Held = BoxOf(*Building, Now.Status))
                Contents(*Held, Now, Now.Value, Now.Max);
            Now.Value *= .001f; // litres
            Now.Max *= .001f;
            Now.Extra = FMath::RoundToFloat(NetChangeOf(Now.Value, Seconds) * 10.f) / 10.f;
            break;
        }
        auto *Fluids = Cast<IFGFluidIntegrantInterface>(Building);
        const FFluidBox *Box = Fluids ? Fluids->GetFluidBox() : nullptr;
        if (!Box)
            break;
        const TArray<UFGPipeConnectionComponent *> Ports = Fluids->GetPipeConnections();
        for (const UFGPipeConnectionComponent *Port : Ports)
            if (Port && !Now.Item)
                Now.Item = Port->GetFluidDescriptor();
        if (Now.Kind == EHypermonitorsKind::Tank)
        {
            Now.Value = Box->Content;
            Now.Max = Box->MaxContent;
            Now.Extra = FMath::RoundToFloat(NetChangeOf(Box->Content, Seconds) * 10.f) / 10.f;
            break;
        }
        // Signed in a pipe: sloshing back and forth is no flow. Pumps, valves and junctions only know what leaves them.
        const float Flow = (Building->IsA<AFGBuildablePipeline>() ? Box->FlowThrough : Box->FlowDrain) * 60.f;
        SmoothedFlow = Age <= Seconds ? Flow : FMath::Lerp(SmoothedFlow, Flow, Blend(Seconds, 5.f));
        Now.Value = FMath::Abs(SmoothedFlow) < 0.05f ? 0.f : FMath::Abs(SmoothedFlow);
        Now.Max = Box->FlowLimit * 60.f;
        Now.Extra = Box->MaxContent > 0.f ? FMath::Clamp(Box->Content / Box->MaxContent, 0.f, 1.f) : 0.f;
        break;
    }
    case EHypermonitorsKind::Machine:
    {
        if (const auto *Maker = Cast<AFGBuildableManufacturer>(Building))
        {
            const float Cycle = Maker->GetProductionCycleTime(); // at its clock speed
            const TArray<FItemAmount> Products = Maker->GetCurrentRecipe() ? UFGRecipe::GetProducts(Maker->GetCurrentRecipe()) : TArray<FItemAmount>();
            if (Products.Num() && Cycle > 0.f)
            {
                Now.Item = Products[0].ItemClass;
                Now.Max = Products[0].Amount * 60.f / Cycle * Maker->GetCurrentProductionBoost() * (Now.IsFluid() ? 0.001f : 1.f);
            }
        }
        else if (const auto *Miner = Cast<AFGBuildableResourceExtractor>(Building))
        {
            if (const IFGExtractableResourceInterface *Resource = Miner->GetExtractableResource().GetInterface())
                Now.Item = Resource->GetResourceClass();
            Now.Max = Miner->GetExtractionPerMinute(); // m³ already, for a fluid
        }
        Now.Status = StatusOf(*Factory);
        const float Share = DutyOf(*Factory, Seconds);
        if (Now.Status == EHypermonitorsStatus::Idle && Share < 0.01f) // not between two cycles
            Now.Status = HypermonitorsMeasuring::WhyIdle(*Factory);
        const bool bStopped = Now.Status == EHypermonitorsStatus::Paused || Now.Status == EHypermonitorsStatus::NoPower;
        Now.Value = bStopped ? 0.f : Now.Max * (Share > 0.99f ? 1.f : Share < 0.01f ? 0.f : Share);
        Now.Extra = Power ? Power->GetActualConsumption() : 0.f;
        break;
    }
    case EHypermonitorsKind::Generator:
    {
        const auto *Generator = CastChecked<AFGBuildableGenerator>(Building);
        const auto *Geyser = Cast<AFGBuildableGeneratorGeoThermal>(Generator);
        if (const auto *Burner = Cast<AFGBuildableGeneratorFuel>(Generator))
            Now.Item = Burner->GetCurrentFuelClass();
        Now.Value = Power ? Power->GetBaseProduction() + Power->GetRegulatedDynamicProduction() : 0.f;
        Now.Max = Geyser ? Geyser->GetMaxPowerProduction() : Generator->GetPowerProductionCapacity();
        Now.Status = Generator->IsProductionPaused()          ? EHypermonitorsStatus::Paused
                     : Power && Power->IsFuseTriggered()      ? EHypermonitorsStatus::NoPower
                     : Generator->IsProducing()               ? EHypermonitorsStatus::Running
                                                              : EHypermonitorsStatus::Idle;
        break;
    }
    case EHypermonitorsKind::Storage:
    {
        const UFGInventoryComponent *Box = BoxOf(*Building, Now.Status);
        if (!Box)
            break;
        Contents(*Box, Now, Now.Value, Now.Max);
        Now.Extra = FMath::RoundToFloat(NetChangeOf(Now.Value, Seconds));
        break;
    }
    case EHypermonitorsKind::PowerStorage:
    {
        const auto *Battery = CastChecked<AFGBuildablePowerStorage>(Building);
        Now.Value = Battery->GetPowerStore();
        Now.Max = Battery->GetPowerStoreCapacity();
        Now.Extra = Battery->GetPowerInput() - Battery->GetPowerOutput();
        break;
    }
    case EHypermonitorsKind::Grid:
        if (UFGPowerCircuit *Circuit = CircuitOf(Building))
        {
            FPowerCircuitStats Stats;
            Circuit->GetStats(Stats);
            Now.Value = Stats.PowerConsumed;
            Now.Max = Stats.PowerProductionCapacity;
            Now.Extra = Stats.PowerProduced;
            if (Circuit->IsFuseTriggered())
                Now.Status = EHypermonitorsStatus::NoPower;
        }
        break;
    case EHypermonitorsKind::Consumer:
        Now.Status = StatusOf(*Factory);
        if (Now.Status == EHypermonitorsStatus::Idle && !(IsGamePortal(*Building) && !CastChecked<AFGBuildablePortalBase>(Building)->IsPortalTraversable()))
            Now.Status = EHypermonitorsStatus::Ready; // it makes nothing, so it only waits to be used
        if (const auto *Trains = Cast<AFGBuildableTrainPlatform>(Building); Trains && Trains->GetDockingStatus() != ETrainPlatformDockingStatus::ETPDS_None && Now.Status != EHypermonitorsStatus::NoPower && Now.Status != EHypermonitorsStatus::Paused)
            Now.Status = EHypermonitorsStatus::Docked;
        Now.Value = Now.Extra = Power ? Power->GetActualConsumption() : 0.f;
        Now.Max = Factory->GetProducingPowerConsumption();
        break;
    case EHypermonitorsKind::Sink:
        MeasureSink(Now, *CastChecked<AFGBuildableFactory>(Building));
        break;
    case EHypermonitorsKind::DronePort:
        MeasurePort(Now, *CastChecked<AFGBuildableDroneStation>(Building), Seconds);
        break;
    case EHypermonitorsKind::Flow:
        MeasureFlow(Now, *Building, Seconds);
        break;
    default:
        break;
    }
    Label(*Building, Now);
    Choose(Now, Settings.Metric);
    // Whatever another mod's building answers, only finite numbers go out.
    for (float *Number : {&Now.Value, &Now.Max, &Now.Extra, &Now.Coupons, &Now.Base, &Now.BaseMax})
        if (!FMath::IsFinite(*Number))
            *Number = 0.f;
    return Now;
}

void AHypermonitorsSensor::Sample(float Seconds)
{
    using namespace HypermonitorsMeasuring;
    if (!IsValid(Target) || Target->GetIsDismantled())
    {
        Target = nullptr;
        RetryTimer -= Seconds;
        if (TargetKind != EHypermonitorsKind::None && RetryTimer <= 0.f)
        {
            RetryTimer = RetryWait;
            RetryWait = FMath::Min(RetryWait * 2.f, 30.f); // it may never come back
            FindTarget();
        }
    }
    else if (TargetKind != KindOf(Target))
    {
        // Its alarms were in another unit: a drone port saved by 0.1.0 (MW), or a building whose mod now counts what it moves, or no longer does.
        if (TargetKind == EHypermonitorsKind::Consumer || TargetKind == EHypermonitorsKind::Flow ||
            (TargetKind != EHypermonitorsKind::None && KindOf(Target) == EHypermonitorsKind::Flow))
            Settings.AlarmBelow = Settings.AlarmAbove = -1.f;
        RememberTarget(); // not at BeginPlay: on a load its target may not have begun yet. A save can have an older kind for it.
        FlushNetDormancy();
    }
    Age += Seconds;
    FHypermonitorsReading Now = Measure(Seconds);

    EHypermonitorsAlarm Alarm = EHypermonitorsAlarm::None;
    if (Now.Kind != EHypermonitorsKind::None && Age >= SettleSeconds &&
        !(Now.Kind == EHypermonitorsKind::DronePort && Now.Metric == EHypermonitorsMetric::Main && Visits.Num() < 2 && PortClock < 600.f) &&
        !(Now.Kind == EHypermonitorsKind::Flow && Now.Metric == EHypermonitorsMetric::Main && Age < 60.f)) // not known yet; bursts take a minute to average out
        Alarm = Settings.AlarmBelow >= 0.f && Now.Value < Settings.AlarmBelow   ? EHypermonitorsAlarm::Low
                : Settings.AlarmAbove >= 0.f && Now.Value > Settings.AlarmAbove ? EHypermonitorsAlarm::High
                                                                                : EHypermonitorsAlarm::None;
    // Two samples in a row to go on or off, so one odd sample does neither.
    AlarmSamples = Alarm == Reading.Alarm ? 0 : AlarmSamples + 1;
    Now.Alarm = Now.Kind == EHypermonitorsKind::None || AlarmSamples >= 2 ? Alarm : Reading.Alarm;
    if (Now.Alarm == Alarm)
        AlarmSamples = 0;

    HistoryTimer += Seconds;
    if (HistoryTimer >= HistorySeconds)
    {
        HistoryTimer -= HistorySeconds;
        if (History.Num() >= HistoryPoints)
            History.RemoveAt(0);
        History.Add(Now.Value);
        if (Settings.Face == EHypermonitorsFace::Graph)
        {
            Drawn = History;
            FlushNetDormancy();
            Refresh();
        }
    }
    if (!Now.DiffersFrom(Reading))
        return;
    Reading = Now;
    FlushNetDormancy();
    Refresh();
}
