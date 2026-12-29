// Text: names, numbers and units of readings, made on the client in the player's language. And cleaning what players type.
#include "Buildables/FGBuildable.h"
#include "HypermonitorsTypes.h"
#include "Resources/FGItemDescriptor.h"

namespace HypermonitorsWords
{
FText Number(float Value)
{
    FNumberFormattingOptions Options;
    if (FMath::Abs(Value) >= 1e6f) // "17.25M": in full it would leave a row no room for the name
    {
        Options.MaximumFractionalDigits = 2;
        return FText::Format(INVTEXT("{0}M"), FText::AsNumber(Value / 1e6f, &Options));
    }
    Options.MaximumFractionalDigits = FMath::Abs(Value) < 100.f ? 1 : 0;
    return FText::AsNumber(Value, &Options);
}

FText Duration(float Minutes)
{
    if (Minutes < 100.f)
        return FText::Format(NSLOCTEXT("Hypermonitors", "TextMinutes", "{0} min"), FText::AsNumber(FMath::Max(1, FMath::RoundToInt(Minutes))));
    if (Minutes < 48.f * 60.f)
        return FText::Format(NSLOCTEXT("Hypermonitors", "TextHours", "{0} h"), FText::AsNumber(FMath::RoundToInt(Minutes / 60.f)));
    return FText::Format(NSLOCTEXT("Hypermonitors", "TextDays", "{0} days"), FText::AsNumber(FMath::RoundToInt(FMath::Min(Minutes / 1440.f, 999.f))));
}

/** "full in 12 min" or "empty in 2 h"; PerMinute in the unit of the content. */
void AddTimeLeft(TArray<FText> &Parts, const FHypermonitorsReading &Reading, float PerMinute)
{
    if (PerMinute > 0.f && Reading.Max > Reading.Value)
        Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextFullIn", "full in {0}"), Duration((Reading.Max - Reading.Value) / PerMinute)));
    else if (PerMinute < 0.f && Reading.Value > 0.f)
        Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextEmptyIn", "empty in {0}"), Duration(Reading.Value / -PerMinute)));
}

/** What an unnamed sensor without an item reads, when it has no building either (totals). */
FText KindName(const FHypermonitorsReading &Reading)
{
    if (Reading.Metric != EHypermonitorsMetric::Main)
        return HypermonitorsText::Metric(Reading);
    switch (Reading.Kind)
    {
    case EHypermonitorsKind::Generator:
        return NSLOCTEXT("Hypermonitors", "TextGenerators", "Generators");
    case EHypermonitorsKind::Consumer:
        return NSLOCTEXT("Hypermonitors", "TextConsumers", "Power used");
    case EHypermonitorsKind::PowerStorage:
        return NSLOCTEXT("Hypermonitors", "TextBatteries", "Power storage");
    case EHypermonitorsKind::Grid:
        return NSLOCTEXT("Hypermonitors", "TextGrid", "Power grid");
    case EHypermonitorsKind::None:
        return NSLOCTEXT("Hypermonitors", "TextSensor", "Sensor");
    default:
        return NSLOCTEXT("Hypermonitors", "TextNoItem", "No item");
    }
}

FText MixedItems() { return NSLOCTEXT("Hypermonitors", "TextMixed", "Mixed items"); }

/** Mixed, or empty without one. */
FText ItemName(const FHypermonitorsReading &Reading)
{
    return Reading.bMixed ? MixedItems() : Reading.Item ? UFGItemDescriptor::GetItemName(Reading.Item) : FText::GetEmpty();
}

/** "Hyper Item Spawner", "Hyper-Container", "Conteneur Hyper Mk.2": the word on its own goes, wherever a language puts it. */
FString WithoutHyper(const FString &Name)
{
    static const FString Word = TEXT("Hyper");
    const int32 At = Name.Find(Word, ESearchCase::CaseSensitive), End = At + Word.Len();
    if (At == INDEX_NONE || (At > 0 && Name[At - 1] != TEXT(' ')) || (End < Name.Len() && Name[End] != TEXT(' ') && Name[End] != TEXT('-')))
        return Name;
    FString Out = (Name.Left(At) + Name.Mid(End + 1)).TrimStartAndEnd();
    if (Out.IsEmpty())
        return Name;
    Out[0] = FChar::ToUpper(Out[0]);
    return Out;
}

/** Trimmed, without control characters (a line break in a name would break every list), and at most Max long. */
void CleanLine(FString &Line, int32 Max)
{
    FString Kept;
    for (const TCHAR Char : Line)
        if (Char >= 0x20 && (Char < 0x7F || Char > 0x9F))
            Kept.AppendChar(Char);
    Kept.TrimStartAndEndInline();
    Kept.LeftInline(Max);
    // Not half of an emoji.
    if (Kept.Len() == Max && Kept[Max - 1] >= 0xD800 && Kept[Max - 1] <= 0xDBFF)
        Kept.LeftChopInline(1);
    Kept.TrimEndInline();
    Line = MoveTemp(Kept);
}

void CleanAlarm(float &Value) { Value = FMath::IsFinite(Value) && Value >= 0.f ? FMath::Min(Value, 1.e9f) : -1.f; }
} // namespace HypermonitorsWords

void FHypermonitorsSensorSettings::Clean()
{
    HypermonitorsWords::CleanLine(Name, MaxName);
    HypermonitorsWords::CleanLine(Network, MaxNetwork);
    HypermonitorsWords::CleanAlarm(AlarmBelow);
    HypermonitorsWords::CleanAlarm(AlarmAbove);
    if (Metric > EHypermonitorsMetric::Distance)
        Metric = EHypermonitorsMetric::Main;
    if (Face > EHypermonitorsFace::Sign)
        Face = EHypermonitorsFace::Reading;
}

void FHypermonitorsScreenSettings::Clean()
{
    HypermonitorsWords::CleanLine(Title, FHypermonitorsSensorSettings::MaxName);
    HypermonitorsWords::CleanLine(Network, FHypermonitorsSensorSettings::MaxNetwork);
    if (Layout > EHypermonitorsLayout::Board)
        Layout = EHypermonitorsLayout::Auto;
    if (Sort > EHypermonitorsSort::Emptiest)
        Sort = EHypermonitorsSort::Name;
    PerPage = FMath::Clamp(PerPage, 0, 999);
    PageSeconds = FMath::Clamp(PageSeconds, 2, 999);
}

void FHypermonitorsTile::Clean()
{
    HypermonitorsWords::CleanLine(Text, Kind == EHypermonitorsTile::Heading ? FHypermonitorsSensorSettings::MaxName : FHypermonitorsSensorSettings::MaxNetwork);
    if (Kind > EHypermonitorsTile::Totals)
        Kind = EHypermonitorsTile::Heading;
    if (Look > EHypermonitorsFace::Sign)
        Look = EHypermonitorsFace::Reading;
}

FText HypermonitorsText::NetworkName(const FString &Network)
{
    return Network.IsEmpty() ? NSLOCTEXT("Hypermonitors", "TextMainNetwork", "Main") : FText::FromString(Network);
}

FText HypermonitorsText::Name(const FString &Name, const FHypermonitorsReading &Reading)
{
    if (!Name.IsEmpty())
        return FText::FromString(Name);
    const FText Item = HypermonitorsWords::ItemName(Reading), Where = Title(Name, Reading);
    return Item.IsEmpty() || !Reading.Target ? Where : FText::Format(NSLOCTEXT("Hypermonitors", "TextItemAtBuilding", "{0}, {1}"), Where, Item);
}

FText HypermonitorsText::Machine(const FHypermonitorsReading &Reading)
{
    if (!Reading.Target)
        return FText::GetEmpty();
    const FText &Full = Reading.Target.GetDefaultObject()->mDisplayName;
    if (Reading.Target->GetPathName().StartsWith(TEXT("/Game/")))
        return Full;
    return FText::FromString(HypermonitorsWords::WithoutHyper(Full.ToString()));
}

FText HypermonitorsText::Title(const FString &Name, const FHypermonitorsReading &Reading)
{
    if (!Name.IsEmpty())
        return FText::FromString(Name);
    if (Reading.Target)
        return Reading.Title.IsEmpty() ? Machine(Reading) : FText::FromString(Reading.Title);
    const FText Item = HypermonitorsWords::ItemName(Reading);
    return Item.IsEmpty() ? HypermonitorsWords::KindName(Reading) : Item;
}

FText HypermonitorsText::Subject(const FString &Name, const FHypermonitorsReading &Reading)
{
    if (!Reading.Target)
        return FText::GetEmpty();
    TArray<FText> Parts;
    if (!Name.IsEmpty() || !Reading.Title.IsEmpty())
        Parts.Add(Machine(Reading));
    Parts.Add(HypermonitorsWords::ItemName(Reading));
    Parts.Add(Reading.Route);
    Parts.RemoveAll([](const FText &Each) { return Each.IsEmpty(); });
    return FText::Join(INVTEXT(" · "), Parts);
}

FText HypermonitorsText::Summary(const FHypermonitorsReading &Reading)
{
    TArray<FText> Parts;
    if (Reading.Metric != EHypermonitorsMetric::Main)
        Parts.Add(Metric(Reading));
    if (const FText State = Status(Reading); !State.IsEmpty())
        Parts.Add(State);
    if (Reading.Share() >= 0.f && Reading.Metric != EHypermonitorsMetric::Percent && !Reading.IsOut() && !Reading.IsStopped())
        Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "UiShareOf", "{0} of {1}"), FText::AsPercent(Reading.Share()), Amount(Reading, Reading.Max)));
    return FText::Join(INVTEXT(" · "), Parts);
}

FText HypermonitorsText::Metric(const FHypermonitorsReading &Reading)
{
    switch (Reading.Metric)
    {
    case EHypermonitorsMetric::Percent:
        return Reading.Kind == EHypermonitorsKind::Machine ? NSLOCTEXT("Hypermonitors", "MetricEfficiency", "Efficiency")
               : Reading.Kind == EHypermonitorsKind::Belt || Reading.Kind == EHypermonitorsKind::Generator || Reading.Kind == EHypermonitorsKind::Grid
                   ? NSLOCTEXT("Hypermonitors", "MetricLoad", "Load")
                   : NSLOCTEXT("Hypermonitors", "MetricFill", "How full");
    case EHypermonitorsMetric::Power:
        return NSLOCTEXT("Hypermonitors", "TextConsumers", "Power used");
    case EHypermonitorsMetric::Change:
        return Reading.Kind == EHypermonitorsKind::PowerStorage ? NSLOCTEXT("Hypermonitors", "MetricPowerFlow", "Power in or out") : NSLOCTEXT("Hypermonitors", "MetricChange", "Gain or loss");
    case EHypermonitorsMetric::FuelUse:
        return NSLOCTEXT("Hypermonitors", "MetricFuelUse", "Fuel use");
    case EHypermonitorsMetric::FuelLeft:
        return NSLOCTEXT("Hypermonitors", "MetricFuelLeft", "Fuel left");
    case EHypermonitorsMetric::Produced:
        return NSLOCTEXT("Hypermonitors", "MetricProduced", "Power produced");
    case EHypermonitorsMetric::Points:
        return NSLOCTEXT("Hypermonitors", "MetricPoints", "Points");
    case EHypermonitorsMetric::Coupons:
        return NSLOCTEXT("Hypermonitors", "MetricCoupons", "Coupons");
    case EHypermonitorsMetric::Stock:
        if (Reading.Kind == EHypermonitorsKind::Flow)
            return NSLOCTEXT("Hypermonitors", "MetricContents", "Contents");
        return NSLOCTEXT("Hypermonitors", "MetricStock", "Delivered stock");
    case EHypermonitorsMetric::RoundTrip:
        return NSLOCTEXT("Hypermonitors", "MetricRoundTrip", "Round trip");
    case EHypermonitorsMetric::Distance:
        return NSLOCTEXT("Hypermonitors", "MetricDistance", "Drone distance");
    default:
        break;
    }
    switch (Reading.Kind)
    {
    case EHypermonitorsKind::Flow:
        if (!Reading.IsFluid())
            return NSLOCTEXT("Hypermonitors", "MetricItems", "Items a minute");
        [[fallthrough]];
    case EHypermonitorsKind::Pipe:
        return NSLOCTEXT("Hypermonitors", "MetricFlow", "Flow");
    case EHypermonitorsKind::Machine:
        return NSLOCTEXT("Hypermonitors", "MetricOutput", "Output");
    case EHypermonitorsKind::Generator:
        return NSLOCTEXT("Hypermonitors", "MetricPowerOutput", "Power output");
    case EHypermonitorsKind::Storage:
    case EHypermonitorsKind::Tank:
        return NSLOCTEXT("Hypermonitors", "MetricContents", "Contents");
    case EHypermonitorsKind::PowerStorage:
        return NSLOCTEXT("Hypermonitors", "MetricCharge", "Charge");
    case EHypermonitorsKind::Consumer:
        return NSLOCTEXT("Hypermonitors", "MetricStatus", "Status");
    case EHypermonitorsKind::Grid:
        return NSLOCTEXT("Hypermonitors", "TextConsumers", "Power used");
    default:
        return NSLOCTEXT("Hypermonitors", "MetricItems", "Items a minute");
    }
}

FText HypermonitorsText::Unit(const FHypermonitorsReading &Reading)
{
    switch (Reading.Metric)
    {
    case EHypermonitorsMetric::Percent:
        return INVTEXT("%");
    case EHypermonitorsMetric::Power:
    case EHypermonitorsMetric::Produced:
        return NSLOCTEXT("Hypermonitors", "UnitPower", "MW");
    case EHypermonitorsMetric::Change:
        if (Reading.Kind == EHypermonitorsKind::PowerStorage)
            return NSLOCTEXT("Hypermonitors", "UnitPower", "MW");
        [[fallthrough]];
    case EHypermonitorsMetric::FuelUse:
        return Reading.Kind == EHypermonitorsKind::Tank || Reading.IsFluid() ? NSLOCTEXT("Hypermonitors", "UnitFluidRate", "m³/min") : NSLOCTEXT("Hypermonitors", "UnitItemRate", "items/min");
    case EHypermonitorsMetric::FuelLeft:
    case EHypermonitorsMetric::Stock:
        return Reading.IsFluid() ? NSLOCTEXT("Hypermonitors", "UnitFluid", "m³") : NSLOCTEXT("Hypermonitors", "UnitItems", "items");
    case EHypermonitorsMetric::Points:
        return NSLOCTEXT("Hypermonitors", "UnitPoints", "points/min");
    case EHypermonitorsMetric::Coupons:
        return NSLOCTEXT("Hypermonitors", "UnitCoupons", "coupons/min");
    case EHypermonitorsMetric::RoundTrip:
        return NSLOCTEXT("Hypermonitors", "UnitSeconds", "s");
    case EHypermonitorsMetric::Distance:
        return NSLOCTEXT("Hypermonitors", "UnitMetres", "m");
    default:
        break;
    }
    switch (Reading.Kind)
    {
    case EHypermonitorsKind::Machine:
    case EHypermonitorsKind::Flow:
        if (!Reading.IsFluid())
            break;
        [[fallthrough]];
    case EHypermonitorsKind::Pipe:
        return NSLOCTEXT("Hypermonitors", "UnitFluidRate", "m³/min");
    case EHypermonitorsKind::Generator:
    case EHypermonitorsKind::Grid:
    case EHypermonitorsKind::Consumer:
        return NSLOCTEXT("Hypermonitors", "UnitPower", "MW");
    case EHypermonitorsKind::Storage:
        return NSLOCTEXT("Hypermonitors", "UnitItems", "items");
    case EHypermonitorsKind::Tank:
        return NSLOCTEXT("Hypermonitors", "UnitFluid", "m³");
    case EHypermonitorsKind::PowerStorage:
        return NSLOCTEXT("Hypermonitors", "UnitEnergy", "MWh");
    case EHypermonitorsKind::None:
        return FText::GetEmpty();
    default:
        break;
    }
    return NSLOCTEXT("Hypermonitors", "UnitItemRate", "items/min");
}

FText HypermonitorsText::Amount(const FHypermonitorsReading &Reading, float Value)
{
    using enum EHypermonitorsMetric;
    if (Reading.Metric == Percent)
        return FText::AsPercent(Value / 100.f);
    FText Number = HypermonitorsWords::Number(Value);
    if (Reading.Metric == Coupons && Value < 10.f)
    {
        FNumberFormattingOptions Options;
        Options.MaximumFractionalDigits = 2;
        Number = FText::AsNumber(Value, &Options);
    }
    if ((Reading.Kind == EHypermonitorsKind::Storage && Reading.Metric == Main) || ((Reading.Metric == Stock || Reading.Metric == FuelLeft) && !Reading.IsFluid()))
        return FText::Format(NSLOCTEXT("Hypermonitors", "TextItemCount", "{0} {0}|plural(one=item,other=items)"), FMath::RoundToInt64(Value));
    return Reading.Kind == EHypermonitorsKind::None ? Number : FText::Format(NSLOCTEXT("Hypermonitors", "TextAmount", "{0} {1}"), Number, Unit(Reading));
}

FText HypermonitorsText::Value(const FHypermonitorsReading &Reading)
{
    if (Reading.Kind == EHypermonitorsKind::None)
        return INVTEXT("-");
    if (Reading.IsState())
        return Status(Reading);
    if (Reading.Max <= 0.f)
        return Amount(Reading, Reading.Value);
    const FText Now = HypermonitorsWords::Number(Reading.Value), Max = HypermonitorsWords::Number(Reading.Max);
    const bool bMain = Reading.Metric == EHypermonitorsMetric::Main, bHeld = Reading.Metric == EHypermonitorsMetric::Stock || Reading.Metric == EHypermonitorsMetric::FuelLeft;
    if ((Reading.Kind == EHypermonitorsKind::Storage && bMain) || (bHeld && !Reading.IsFluid()))
        return FText::Format(NSLOCTEXT("Hypermonitors", "TextContent", "{0} / {1}"), Now, Max);
    if (((Reading.Kind == EHypermonitorsKind::Tank || Reading.Kind == EHypermonitorsKind::PowerStorage) && bMain) || bHeld)
        return FText::Format(NSLOCTEXT("Hypermonitors", "TextContentUnit", "{0} / {1} {2}"), Now, Max, Unit(Reading));
    return Amount(Reading, Reading.Value);
}

FText HypermonitorsText::Status(const FHypermonitorsReading &Reading)
{
    if (Reading.Kind == EHypermonitorsKind::None)
        return NSLOCTEXT("Hypermonitors", "StatusNoTarget", "Nothing attached");
    switch (Reading.Status)
    {
    case EHypermonitorsStatus::Running:
        return NSLOCTEXT("Hypermonitors", "StatusRunning", "Running");
    case EHypermonitorsStatus::Idle:
        return NSLOCTEXT("Hypermonitors", "StatusIdle", "Idle");
    case EHypermonitorsStatus::Paused:
        return NSLOCTEXT("Hypermonitors", "StatusPaused", "Paused");
    case EHypermonitorsStatus::NoPower:
        return NSLOCTEXT("Hypermonitors", "StatusNoPower", "No power");
    case EHypermonitorsStatus::Loading:
        return NSLOCTEXT("Hypermonitors", "StatusLoading", "Loading");
    case EHypermonitorsStatus::Unloading:
        return NSLOCTEXT("Hypermonitors", "StatusUnloading", "Unloading");
    case EHypermonitorsStatus::Flying:
        return NSLOCTEXT("Hypermonitors", "StatusFlying", "Flying");
    case EHypermonitorsStatus::Docked:
        return NSLOCTEXT("Hypermonitors", "StatusDocked", "Docked");
    case EHypermonitorsStatus::NoFuel:
        return NSLOCTEXT("Hypermonitors", "StatusNoFuel", "No fuel");
    case EHypermonitorsStatus::Blocked:
        return NSLOCTEXT("Hypermonitors", "StatusBlocked", "Can't unload");
    case EHypermonitorsStatus::Ready:
        return NSLOCTEXT("Hypermonitors", "StatusReady", "Ready");
    case EHypermonitorsStatus::NotConnected:
        return NSLOCTEXT("Hypermonitors", "StatusNotConnected", "Not connected");
    case EHypermonitorsStatus::NothingChosen:
        return NSLOCTEXT("Hypermonitors", "StatusNothingChosen", "Nothing chosen");
    case EHypermonitorsStatus::Full:
        return NSLOCTEXT("Hypermonitors", "StatusFull", "Output blocked");
    case EHypermonitorsStatus::NoInput:
        return NSLOCTEXT("Hypermonitors", "StatusNoInput", "Nothing coming in");
    default:
        return Reading.IsStopped() ? NSLOCTEXT("Hypermonitors", "StatusIdle", "Idle") : FText::GetEmpty(); // a standing belt or pipe
    }
}

FText HypermonitorsText::Detail(const FHypermonitorsReading &Reading, bool bSubject)
{
    using namespace HypermonitorsWords;
    using enum EHypermonitorsMetric;
    TArray<FText> Parts;
    // The number chosen says what it is, and the main one moves down here.
    if (Reading.Metric != Main)
    {
        Parts.Add(Metric(Reading));
        if (Reading.Kind != EHypermonitorsKind::Consumer)
            Parts.Add(Value(Reading.Main()));
    }
    if (bSubject && !Reading.Route.IsEmpty()) // early: a display cuts the end off
        Parts.Add(Reading.Route);
    const auto AddItem = [&] {
        if (const FText Item = ItemName(Reading); bSubject && !Item.IsEmpty())
            Parts.Add(Item);
    };
    if (Reading.Kind != EHypermonitorsKind::DronePort) // there, after where its drone is: a display cuts the end off
        AddItem();
    if (const FText State = Status(Reading); !State.IsEmpty() && !Reading.IsState()) // there it is the value
        Parts.Add(State);
    const auto Megawatts = [&Reading] { return FText::Format(NSLOCTEXT("Hypermonitors", "TextMegawatts", "{0} MW"), Number(FMath::Abs(Reading.Extra))); };
    switch (Reading.Kind)
    {
    case EHypermonitorsKind::Consumer:
        if (Reading.IsState())
            Parts.Add(Megawatts());
        break;
    case EHypermonitorsKind::Machine:
        if (Reading.BaseMax > 0.f && Reading.Metric != Percent)
            Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextEfficiency", "{0} efficiency"), FText::AsPercent(Reading.Main().Share())));
        if (Reading.Extra > 0.f && Reading.Metric != Power)
            Parts.Add(Megawatts());
        break;
    case EHypermonitorsKind::Flow:
        if (Reading.Extra < 0.f || Reading.Metric == Stock)
            break;
        [[fallthrough]];
    case EHypermonitorsKind::Pipe:
        if (Reading.Metric != Percent)
            Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextFill", "{0} full"), FText::AsPercent(Reading.Extra)));
        break;
    case EHypermonitorsKind::Storage:
    case EHypermonitorsKind::Tank:
        if (Reading.Extra != 0.f && Reading.Metric != Change)
            Parts.Add(FText::Format(Reading.Extra > 0.f ? NSLOCTEXT("Hypermonitors", "TextGaining", "+{0}/min") : NSLOCTEXT("Hypermonitors", "TextLosing", "-{0}/min"),
                                    Number(FMath::Abs(Reading.Extra))));
        AddTimeLeft(Parts, Reading.Main(), Reading.Extra);
        break;
    case EHypermonitorsKind::PowerStorage:
        if (FMath::Abs(Reading.Extra) < 0.05f)
            break;
        if (Reading.Metric != Change)
            Parts.Add(FText::Format(Reading.Extra > 0.f ? NSLOCTEXT("Hypermonitors", "TextCharging", "charging at {0}") : NSLOCTEXT("Hypermonitors", "TextDischarging", "giving {0}"),
                                Megawatts()));
        AddTimeLeft(Parts, Reading.Main(), Reading.Extra / 60.f); // MW is MWh an hour
        break;
    case EHypermonitorsKind::Sink:
    {
        if (Reading.Extra <= 0.f)
            break;
        FNumberFormattingOptions Options;
        Options.MaximumFractionalDigits = Reading.Coupons < 10.f ? 2 : 0;
        if (Reading.Coupons >= 0.01f && Reading.Metric != Coupons)
            Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextCoupons", "{0} coupons/min"), FText::AsNumber(Reading.Coupons, &Options)));
        if (Reading.Metric != Points)
            Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextPoints", "{0} points/min"), Number(Reading.Extra)));
        break;
    }
    case EHypermonitorsKind::Grid:
        if (Reading.Metric != Produced)
            Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextProduced", "{0} produced"), Megawatts()));
        break;
    case EHypermonitorsKind::DronePort:
        // The distance first: a port's name can be long.
        if (Reading.Away > 0.f && Reading.Metric != Distance)
            Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextLeft", "{0} left"),
                                    Reading.Away < 1000.f ? FText::Format(NSLOCTEXT("Hypermonitors", "TextMetres", "{0} m"), Number(Reading.Away))
                                                          : FText::Format(NSLOCTEXT("Hypermonitors", "TextKilometres", "{0} km"), Number(Reading.Away / 1000.f))));
        if (!Reading.Place.IsEmpty())
            Parts.Add(FText::Format(Reading.Status == EHypermonitorsStatus::Flying ? NSLOCTEXT("Hypermonitors", "TextTo", "to {0}") : NSLOCTEXT("Hypermonitors", "TextAt", "at {0}"),
                                    FText::FromString(Reading.Place)));
        AddItem();
        if (Reading.Extra > 0.f && Reading.Metric != RoundTrip)
            Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextRoundTrip", "round trip {0}"),
                                    Reading.Extra < 120.f ? FText::Format(NSLOCTEXT("Hypermonitors", "TextSeconds", "{0} s"), Number(Reading.Extra)) : Duration(Reading.Extra / 60.f)));
        break;
    default:
        break;
    }
    return FText::Join(INVTEXT(" · "), Parts);
}

TArray<FHypermonitorsRow> HypermonitorsText::Totals(const TArray<FHypermonitorsRow> &Rows)
{
    struct FGroup
    {
        FHypermonitorsRow Row;
        int32 Count = 0;
    };
    TArray<FGroup> Groups;
    for (const FHypermonitorsRow &Row : Rows)
    {
        FHypermonitorsReading From = Row.Reading;
        if (From.IsState()) // only their power adds up
            From.Metric = EHypermonitorsMetric::Power;
        // Two poles on one grid read the same power, so grids don't add up.
        // Nor do shares and trips; and what drones or teleporters carry is seen at both ends.
        using enum EHypermonitorsMetric;
        const bool bMain = From.Metric == Main;
        if (From.Kind == EHypermonitorsKind::None || From.Kind == EHypermonitorsKind::Grid || From.Metric == Percent || From.Metric == RoundTrip || From.Metric == Distance ||
            ((From.Kind == EHypermonitorsKind::DronePort || From.Kind == EHypermonitorsKind::Flow) && bMain))
            continue;
        const bool bGenerator = From.Kind == EHypermonitorsKind::Generator && bMain, bUsed = From.Metric == Power;
        const bool bPower = bGenerator || bUsed || From.Kind == EHypermonitorsKind::Consumer || From.Kind == EHypermonitorsKind::PowerStorage;
        if (!bPower && !From.Item && !From.bMixed) // empty
            continue;
        FGroup *Group = Groups.FindByPredicate([&From, bGenerator, bUsed](const FGroup &Each) {
            const FHypermonitorsReading &Sum = Each.Row.Reading;
            return Sum.Kind == From.Kind && Sum.Metric == From.Metric && (bGenerator || bUsed || (Sum.bMixed == From.bMixed && Sum.Item == From.Item));
        });
        if (!Group)
        {
            Group = &Groups.AddDefaulted_GetRef();
            Group->Row.Reading.Kind = From.Kind;
            Group->Row.Reading.Metric = From.Metric;
            Group->Row.Reading.bMixed = From.bMixed && !bUsed;
            Group->Row.Reading.bFluid = From.bFluid;
            // All generators make the same thing, whatever they burn.
            if (!bGenerator && !bUsed)
                Group->Row.Reading.Item = From.Item;
            // Beside the belts and pipes that carry the same thing.
            if (!bMain && !bPower)
                Group->Row.Name = FText::Format(NSLOCTEXT("Hypermonitors", "TextItemAtBuilding", "{0}, {1}"),
                                                From.bMixed ? HypermonitorsWords::MixedItems() : UFGItemDescriptor::GetItemName(From.Item), Metric(From)).ToString();
            else if (bMain && From.Kind == EHypermonitorsKind::Machine && From.Item)
                Group->Row.Name = FText::Format(NSLOCTEXT("Hypermonitors", "TextMade", "{0} made"), UFGItemDescriptor::GetItemName(From.Item)).ToString();
            else if (bMain && From.Kind == EHypermonitorsKind::Sink)
                Group->Row.Name = FText::Format(NSLOCTEXT("Hypermonitors", "TextSunk", "{0} sunk"), From.bMixed ? HypermonitorsWords::MixedItems() : UFGItemDescriptor::GetItemName(From.Item)).ToString();
        }
        FHypermonitorsReading &Sum = Group->Row.Reading;
        ++Group->Count;
        Sum.Value += From.Value;
        Sum.Max += From.Max;
        Sum.Base += From.Base;
        Sum.BaseMax += From.BaseMax;
        Sum.Coupons += From.Coupons;
        // A pipe's is how full it is: the average.
        Sum.Extra = From.Kind == EHypermonitorsKind::Pipe ? FMath::Lerp(Sum.Extra, From.Extra, 1.f / Group->Count) : Sum.Extra + From.Extra;
    }
    Groups.RemoveAll([](const FGroup &Each) { return Each.Count < 2; });
    Groups.StableSort([](const FGroup &A, const FGroup &B) { return A.Count > B.Count; });
    TArray<FHypermonitorsRow> Out;
    for (FGroup &Each : Groups)
        Out.Add(MoveTemp(Each.Row));
    return Out;
}
