#pragma once
#include "CoreMinimal.h"
#include "FGFactoryClipboard.h"
#include "HypermonitorsTypes.generated.h"

class AFGBuildable;
class UFGItemDescriptor;

DECLARE_LOG_CATEGORY_EXTERN(LogHypermonitors, Log, All);

/** What a sensor is attached to, which decides its headline number and unit (docs/design.md). */
UENUM()
enum class EHypermonitorsKind : uint8
{
    None,         // nothing attached
    Belt,         // items/min
    Pipe,         // m³/min
    Machine,      // items/min or m³/min made or mined
    Generator,    // MW
    Storage,      // items
    Tank,         // m³
    PowerStorage, // MWh
    Grid,         // MW used, of capacity
    Consumer,     // MW: a building that makes nothing
    Sink          // items/min sunk. Saved by number, so new kinds go last.
};

UENUM()
enum class EHypermonitorsStatus : uint8
{
    None, // belts, pipes, storage: nothing to say
    Running,
    Idle,
    Paused,
    NoPower
};

UENUM()
enum class EHypermonitorsAlarm : uint8
{
    None,
    Low,
    High
};

/** How a sensor is held; also which model it shows. */
UENUM()
enum class EHypermonitorsMount : uint8
{
    Belt,
    Pipe,
    Wall, // a vertical surface
    Stand // a surface facing up
};

/** One sensor's reading. Numbers and classes only: the text is made on the client (HypermonitorsText). */
USTRUCT()
struct HYPERMONITORS_API FHypermonitorsReading
{
    GENERATED_BODY()
    UPROPERTY()
    EHypermonitorsKind Kind = EHypermonitorsKind::None;
    UPROPERTY()
    EHypermonitorsStatus Status = EHypermonitorsStatus::None;
    UPROPERTY()
    EHypermonitorsAlarm Alarm = EHypermonitorsAlarm::None;
    /** The headline number, in the unit of Kind (and of Item's form: solid or fluid). */
    UPROPERTY()
    float Value = 0.f;
    /** What Value could be at most; 0 when unknown (no bar). */
    UPROPERTY()
    float Max = 0.f;
    /** Machine, Consumer: MW used. Grid: MW produced. Storage, Tank: net change a minute. PowerStorage: MW in (+) or out (-). Pipe: fill 0..1. Sink: points a minute. */
    UPROPERTY()
    float Extra = 0.f;
    /** Sink: what it adds to the coupons, a minute, at what the next one costs now. */
    UPROPERTY()
    float Coupons = 0.f;
    /** What flows, is made, burnt or stored; none for power, an empty belt or mixed items. */
    UPROPERTY()
    TSubclassOf<UFGItemDescriptor> Item;
    UPROPERTY()
    bool bMixed = false;
    /** The class of the building it is attached to, for its name. */
    UPROPERTY()
    TSubclassOf<AFGBuildable> Target;

    /** Different enough to send and redraw: anything but a number changed, or a number by over 0.5% (and 0.05). */
    bool DiffersFrom(const FHypermonitorsReading &Other) const;
    /** Nothing moves: an idle or paused machine, an empty or standing belt or pipe. */
    bool IsStopped() const
    {
        return Status == EHypermonitorsStatus::Idle || Status == EHypermonitorsStatus::Paused ||
               ((Kind == EHypermonitorsKind::Belt || Kind == EHypermonitorsKind::Pipe) && Value <= 0.f);
    }
    /** 0..1, or -1 without a Max. */
    float Share() const { return Max > 0.f ? FMath::Clamp(Value / Max, 0.f, 1.f) : -1.f; }
    /** Item is a liquid or gas, so amounts of it are m³. */
    bool IsFluid() const;
};

/** What the player sets on a sensor. */
USTRUCT()
struct HYPERMONITORS_API FHypermonitorsSensorSettings
{
    GENERATED_BODY()
    /** "" is named after what it reads. */
    UPROPERTY(SaveGame)
    FString Name;
    /** "" is the default network. */
    UPROPERTY(SaveGame)
    FString Network;
    /** Alarms, in the headline's unit; below 0 is off. */
    UPROPERTY(SaveGame)
    float AlarmBelow = -1.f;
    UPROPERTY(SaveGame)
    float AlarmAbove = -1.f;
    /** Trims, cuts to MaxName/MaxNetwork, drops control characters and makes the numbers finite. */
    void Clean();
    static constexpr int32 MaxName = 40;
    static constexpr int32 MaxNetwork = 24;
};

/** How a screen divides its face. */
UENUM()
enum class EHypermonitorsLayout : uint8
{
    Auto, // whatever makes the text biggest
    OneColumn,
    TwoColumns,
    Tiles // a box each, as an Inline Monitor shows it
};

/** What the player sets on a screen, apart from its picked rows. */
USTRUCT()
struct HYPERMONITORS_API FHypermonitorsScreenSettings
{
    GENERATED_BODY()
    /** "" shows the network's name. */
    UPROPERTY(SaveGame)
    FString Title;
    UPROPERTY(SaveGame)
    FString Network;
    UPROPERTY(SaveGame)
    bool bAllNetworks = false;
    /** A line per item and unit under the rows, adding up everything the screen shows. */
    UPROPERTY(SaveGame)
    bool bTotals = false;
    /** Rows in alarm first. */
    UPROPERTY(SaveGame)
    bool bAlarmsFirst = true;
    UPROPERTY(SaveGame)
    EHypermonitorsLayout Layout = EHypermonitorsLayout::Auto;
    void Clean();
};

/** A sensor as screens and windows list it. */
USTRUCT()
struct HYPERMONITORS_API FHypermonitorsRow
{
    GENERATED_BODY()
    /** The sensor for this session, on server and clients (a far sensor does not exist on a client). Never saved. */
    UPROPERTY()
    int32 Id = 0;
    UPROPERTY()
    FString Name;
    UPROPERTY()
    FString Network;
    UPROPERTY()
    FHypermonitorsReading Reading;
};

UCLASS()
class HYPERMONITORS_API UHypermonitorsSensorClipboard : public UFGFactoryClipboardSettings
{
    GENERATED_BODY()
  public:
    UPROPERTY()
    FHypermonitorsSensorSettings Settings; // the name is not pasted
};

UCLASS()
class HYPERMONITORS_API UHypermonitorsScreenClipboard : public UFGFactoryClipboardSettings
{
    GENERATED_BODY()
  public:
    UPROPERTY()
    FHypermonitorsScreenSettings Settings;
    /** The sensors picked on the copied screen, by session id. */
    UPROPERTY()
    TArray<int32> Picked;
};

/** All text about readings, made on the client in the player's language. */
namespace HypermonitorsText
{
HYPERMONITORS_API FText NetworkName(const FString &Network);
/** The player's name for it, or what it reads: "Fuel, Pipeline Mk.2". */
HYPERMONITORS_API FText Name(const FString &Name, const FHypermonitorsReading &Reading);
/** "600 m³/min", "30 MW", "1,200 / 2,400" (storage). */
HYPERMONITORS_API FText Value(const FHypermonitorsReading &Reading);
/** Number and unit only, for alarm boxes, totals and the graph. */
HYPERMONITORS_API FText Amount(const FHypermonitorsReading &Reading, float Value);
HYPERMONITORS_API FText Unit(const FHypermonitorsReading &Reading);
/** The second line: item, status, MW, fill, time to empty... whichever apply, joined with " · ". */
HYPERMONITORS_API FText Detail(const FHypermonitorsReading &Reading);
HYPERMONITORS_API FText Status(const FHypermonitorsReading &Reading);
/** Rows added up per item and unit (Kind + Item), biggest group first; a group of one is left out. */
HYPERMONITORS_API TArray<FHypermonitorsRow> Totals(const TArray<FHypermonitorsRow> &Rows);
} // namespace HypermonitorsText
