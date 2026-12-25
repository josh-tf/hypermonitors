// Text: names, numbers and units of readings, made on the client in the player's language. And cleaning what players type.
#include "Buildables/FGBuildable.h"
#include "HypermonitorsTypes.h"
#include "Resources/FGItemDescriptor.h"

namespace HypermonitorsWords
{
FText Number(float Value)
{
    FNumberFormattingOptions Options;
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
FText KindName(EHypermonitorsKind Kind)
{
    switch (Kind)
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
}

void FHypermonitorsScreenSettings::Clean()
{
    HypermonitorsWords::CleanLine(Title, FHypermonitorsSensorSettings::MaxName);
    HypermonitorsWords::CleanLine(Network, FHypermonitorsSensorSettings::MaxNetwork);
    if (Layout > EHypermonitorsLayout::Tiles)
        Layout = EHypermonitorsLayout::Auto;
}

FText HypermonitorsText::NetworkName(const FString &Network)
{
    return Network.IsEmpty() ? NSLOCTEXT("Hypermonitors", "TextMainNetwork", "Main") : FText::FromString(Network);
}

FText HypermonitorsText::Name(const FString &Name, const FHypermonitorsReading &Reading)
{
    if (!Name.IsEmpty())
        return FText::FromString(Name);
    const FText Item = Reading.bMixed ? HypermonitorsWords::MixedItems() : Reading.Item ? UFGItemDescriptor::GetItemName(Reading.Item) : FText::GetEmpty();
    const AFGBuildable *Building = Reading.Target ? Reading.Target.GetDefaultObject() : nullptr;
    if (!Building)
        return Item.IsEmpty() ? HypermonitorsWords::KindName(Reading.Kind) : Item;
    return Item.IsEmpty() ? Building->mDisplayName : FText::Format(NSLOCTEXT("Hypermonitors", "TextItemAtBuilding", "{0}, {1}"), Item, Building->mDisplayName);
}

FText HypermonitorsText::Unit(const FHypermonitorsReading &Reading)
{
    switch (Reading.Kind)
    {
    case EHypermonitorsKind::Machine:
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
    const FText Number = HypermonitorsWords::Number(Value);
    if (Reading.Kind == EHypermonitorsKind::Storage)
        return FText::Format(NSLOCTEXT("Hypermonitors", "TextItemCount", "{0} {0}|plural(one=item,other=items)"), FMath::RoundToInt64(Value));
    return Reading.Kind == EHypermonitorsKind::None ? Number : FText::Format(NSLOCTEXT("Hypermonitors", "TextAmount", "{0} {1}"), Number, Unit(Reading));
}

FText HypermonitorsText::Value(const FHypermonitorsReading &Reading)
{
    if (Reading.Kind == EHypermonitorsKind::None)
        return INVTEXT("-");
    if (Reading.Max <= 0.f)
        return Amount(Reading, Reading.Value);
    const FText Now = HypermonitorsWords::Number(Reading.Value), Max = HypermonitorsWords::Number(Reading.Max);
    if (Reading.Kind == EHypermonitorsKind::Storage)
        return FText::Format(NSLOCTEXT("Hypermonitors", "TextContent", "{0} / {1}"), Now, Max);
    if (Reading.Kind == EHypermonitorsKind::Tank || Reading.Kind == EHypermonitorsKind::PowerStorage)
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
    default:
        return FText::GetEmpty();
    }
}

FText HypermonitorsText::Detail(const FHypermonitorsReading &Reading)
{
    using namespace HypermonitorsWords;
    TArray<FText> Parts;
    if (Reading.bMixed)
        Parts.Add(MixedItems());
    else if (Reading.Item)
        Parts.Add(UFGItemDescriptor::GetItemName(Reading.Item));
    if (const FText State = Status(Reading); !State.IsEmpty())
        Parts.Add(State);
    const auto Megawatts = [&Reading] { return FText::Format(NSLOCTEXT("Hypermonitors", "TextMegawatts", "{0} MW"), Number(FMath::Abs(Reading.Extra))); };
    switch (Reading.Kind)
    {
    case EHypermonitorsKind::Machine:
        if (Reading.Max > 0.f)
            Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextEfficiency", "{0} efficiency"), FText::AsPercent(Reading.Share())));
        if (Reading.Extra > 0.f)
            Parts.Add(Megawatts());
        break;
    case EHypermonitorsKind::Pipe:
        Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextFill", "{0} full"), FText::AsPercent(Reading.Extra)));
        break;
    case EHypermonitorsKind::Storage:
    case EHypermonitorsKind::Tank:
        if (Reading.Extra != 0.f)
            Parts.Add(FText::Format(Reading.Extra > 0.f ? NSLOCTEXT("Hypermonitors", "TextGaining", "+{0}/min") : NSLOCTEXT("Hypermonitors", "TextLosing", "-{0}/min"),
                                    Number(FMath::Abs(Reading.Extra))));
        AddTimeLeft(Parts, Reading, Reading.Extra);
        break;
    case EHypermonitorsKind::PowerStorage:
        if (FMath::Abs(Reading.Extra) < 0.05f)
            break;
        Parts.Add(FText::Format(Reading.Extra > 0.f ? NSLOCTEXT("Hypermonitors", "TextCharging", "charging at {0}") : NSLOCTEXT("Hypermonitors", "TextDischarging", "giving {0}"),
                                Megawatts()));
        AddTimeLeft(Parts, Reading, Reading.Extra / 60.f); // MW is MWh an hour
        break;
    case EHypermonitorsKind::Sink:
    {
        if (Reading.Extra <= 0.f)
            break;
        FNumberFormattingOptions Options;
        Options.MaximumFractionalDigits = Reading.Coupons < 10.f ? 2 : 0;
        if (Reading.Coupons >= 0.01f)
            Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextCoupons", "{0} coupons/min"), FText::AsNumber(Reading.Coupons, &Options)));
        Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextPoints", "{0} points/min"), Number(Reading.Extra)));
        break;
    }
    case EHypermonitorsKind::Grid:
        Parts.Add(FText::Format(NSLOCTEXT("Hypermonitors", "TextProduced", "{0} produced"), Megawatts()));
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
        const FHypermonitorsReading &From = Row.Reading;
        // Two poles on one grid read the same power, so grids don't add up.
        if (From.Kind == EHypermonitorsKind::None || From.Kind == EHypermonitorsKind::Grid)
            continue;
        const bool bPower = From.Kind == EHypermonitorsKind::Generator || From.Kind == EHypermonitorsKind::Consumer || From.Kind == EHypermonitorsKind::PowerStorage;
        if (!bPower && !From.Item && !From.bMixed) // empty
            continue;
        FGroup *Group = Groups.FindByPredicate([&From](const FGroup &Each) {
            const FHypermonitorsReading &Sum = Each.Row.Reading;
            return Sum.Kind == From.Kind && Sum.bMixed == From.bMixed && (From.Kind == EHypermonitorsKind::Generator || Sum.Item == From.Item);
        });
        if (!Group)
        {
            Group = &Groups.AddDefaulted_GetRef();
            Group->Row.Reading.Kind = From.Kind;
            Group->Row.Reading.bMixed = From.bMixed;
            // All generators make the same thing, whatever they burn.
            if (From.Kind != EHypermonitorsKind::Generator)
                Group->Row.Reading.Item = From.Item;
            // Beside the belts and pipes that carry the same thing.
            if (From.Kind == EHypermonitorsKind::Machine && From.Item)
                Group->Row.Name = FText::Format(NSLOCTEXT("Hypermonitors", "TextMade", "{0} made"), UFGItemDescriptor::GetItemName(From.Item)).ToString();
            else if (From.Kind == EHypermonitorsKind::Sink)
                Group->Row.Name = FText::Format(NSLOCTEXT("Hypermonitors", "TextSunk", "{0} sunk"), From.bMixed ? HypermonitorsWords::MixedItems() : UFGItemDescriptor::GetItemName(From.Item)).ToString();
        }
        FHypermonitorsReading &Sum = Group->Row.Reading;
        ++Group->Count;
        Sum.Value += From.Value;
        Sum.Max += From.Max;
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
