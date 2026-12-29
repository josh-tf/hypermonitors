#pragma once
#include "CoreMinimal.h"
#include "FGFactoryClipboard.h"
#include "FGIconLibrary.h"
#include "HypermonitorsTypes.generated.h"

class AFGBuildable;
class AHypermonitorsSensor;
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
    Consumer,     // its name and what it is doing: a building that makes and holds nothing. Its MW hardly change, so they are only a choice
    Sink,         // items/min sunk
    DronePort,    // items/min that drones bring and take
    Flow          // items/min or m³/min through another mod's building that counts them itself. Saved by number, so new kinds go last.
};

UENUM()
enum class EHypermonitorsStatus : uint8
{
    None, // belts, pipes, storage: nothing to say
    Running,
    Idle,
    Paused,
    NoPower,
    // A drone port's drone
    Loading,
    Unloading,
    Flying,
    Docked,
    NoFuel,
    Blocked, // can't unload
    Ready,   // Consumer: on and waiting
    // Why a machine or Flow building stands still, where that shows
    NotConnected,
    NothingChosen,
    Full,   // nothing takes what it has
    NoInput // sent by number, so new ones go last
};

/** Which number a sensor reads. AHypermonitorsSensor::MetricsOf says which a kind has. Saved by number, so new ones go last. */
UENUM()
enum class EHypermonitorsMetric : uint8
{
    Main,      // the kind's own (EHypermonitorsKind)
    Percent,   // of the most it can be: load, efficiency or how full
    Power,     // MW used
    Change,    // of what is stored, a minute; MW for power storage
    FuelUse,   // items or m³/min
    FuelLeft,  // items or m³
    Produced,  // MW on the grid
    Points,    // a minute
    Coupons,   // a minute
    Stock,     // items brought to a drone port and not taken yet, or what a Flow building holds
    RoundTrip, // s
    Distance   // m the port's drone still has to fly
};

/** How a monitor's display, and a screen's tile, shows it. */
UENUM()
enum class EHypermonitorsFace : uint8
{
    Reading,
    Graph, // the last 10 minutes
    Sign   // only the number, as big as it goes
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
    /** Machine, Consumer: MW used. Grid: MW produced. Storage, Tank: net change a minute. PowerStorage: MW in (+) or out (-). Pipe: fill 0..1. Flow: the same, or -1 if it holds nothing. Sink: points a minute. */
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
    /** Flow: it moves a fluid, also while Item is unknown. */
    UPROPERTY()
    bool bFluid = false;
    /** The class of the building it is attached to, for its name. */
    UPROPERTY()
    TSubclassOf<AFGBuildable> Target;

    /** Which number Value and Max are; the kind's main one stays in Base and BaseMax. */
    UPROPERTY()
    EHypermonitorsMetric Metric = EHypermonitorsMetric::Main;
    UPROPERTY()
    float Base = 0.f;
    UPROPERTY()
    float BaseMax = 0.f;
    /** Drone port: the port its drone is at or flying to, as players named it, and how far it still is, in m. */
    UPROPERTY()
    FString Place;
    UPROPERTY()
    float Away = 0.f;
    /** Another mod's building: the name its player gave it, and the route or network it is on. The route is that mod's own text, which
     *  replicates with its translation key, so each client reads it in its language. */
    UPROPERTY()
    FString Title;
    UPROPERTY()
    FText Route;
    /** The icon its network was given, one of the game's sign icons. Unset: none. */
    UPROPERTY()
    FPersistentGlobalIconId Icon;

    /** The same reading, showing its main number. */
    FHypermonitorsReading Main() const
    {
        FHypermonitorsReading Out = *this;
        Out.Metric = EHypermonitorsMetric::Main;
        Out.Value = Base;
        Out.Max = BaseMax;
        return Out;
    }
    /** Different enough to send and redraw: anything but a number changed, or a number by over 0.5% (and 0.05). */
    bool DiffersFrom(const FHypermonitorsReading &Other) const;
    /** Nothing moves: an idle or paused machine, an empty or standing belt or pipe. */
    bool IsStopped() const
    {
        return Status == EHypermonitorsStatus::Idle || Status == EHypermonitorsStatus::Paused || Status == EHypermonitorsStatus::Blocked || Status >= EHypermonitorsStatus::NotConnected ||
               ((Kind == EHypermonitorsKind::Belt || Kind == EHypermonitorsKind::Pipe) && Base <= 0.f);
    }
    bool IsOut() const { return Status == EHypermonitorsStatus::NoPower || Status == EHypermonitorsStatus::NoFuel; }
    /** It shows what it is doing, in words. Value is still its MW, for alarms, order and the graph. */
    bool IsState() const { return Kind == EHypermonitorsKind::Consumer && Metric == EHypermonitorsMetric::Main; }
    /** 0..1, or -1 without a Max. */
    float Share() const { return Max > 0.f && !IsState() ? FMath::Clamp(Value / Max, 0.f, 1.f) : -1.f; }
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
    /** Falls back to the main number on a kind that has no such one. */
    UPROPERTY(SaveGame)
    EHypermonitorsMetric Metric = EHypermonitorsMetric::Main;
    UPROPERTY(SaveGame)
    EHypermonitorsFace Face = EHypermonitorsFace::Reading;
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
    Tiles, // a box each, as an Inline Monitor shows it
    Board  // laid out by the player (FHypermonitorsTile). Saved by number, so new ones go last.
};

/** The order of a screen's sensors. Alarms can still go first. */
UENUM()
enum class EHypermonitorsSort : uint8
{
    Name, // picked ones: as picked
    Type, // belts, pipes, machines...
    Highest,
    Lowest,
    Fullest,
    Emptiest // Saved by number, so new ones go last.
};

/** What a tile of a Board shows. */
UENUM()
enum class EHypermonitorsTile : uint8
{
    Sensor,
    Heading,
    List,  // a network's sensors
    Totals // a network's totals
};

/** A box on a Board, in places of its grid (AHypermonitorsScreen::Grid). */
USTRUCT()
struct HYPERMONITORS_API FHypermonitorsTile
{
    GENERATED_BODY()
    UPROPERTY(SaveGame)
    EHypermonitorsTile Kind = EHypermonitorsTile::Sensor;
    UPROPERTY(SaveGame)
    int32 X = 0;
    UPROPERTY(SaveGame)
    int32 Y = 0;
    UPROPERTY(SaveGame)
    int32 W = 1;
    UPROPERTY(SaveGame)
    int32 H = 1;
    /** The sensor, for this session. The server keeps the reference below, so saves and Blueprints keep it right. */
    UPROPERTY()
    int32 Id = 0;
    UPROPERTY(SaveGame, NotReplicated)
    TObjectPtr<AHypermonitorsSensor> Sensor;
    /** A heading's words, or a list's or totals' network. */
    UPROPERTY(SaveGame)
    FString Text;
    /** Look instead of the sensor's own. */
    UPROPERTY(SaveGame)
    bool bOwnLook = false;
    UPROPERTY(SaveGame)
    EHypermonitorsFace Look = EHypermonitorsFace::Reading;
    void Clean();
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
    UPROPERTY(SaveGame)
    EHypermonitorsSort Sort = EHypermonitorsSort::Name;
    /** Sensors a page, where that many fit; 0: as many as fit. Not on a Board or the Handheld Monitor. */
    UPROPERTY(SaveGame)
    int32 PerPage = 0;
    /** How long a page stays. */
    UPROPERTY(SaveGame)
    int32 PageSeconds = DefaultPageSeconds;
    static constexpr int32 DefaultPageSeconds = 8;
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
    UPROPERTY()
    EHypermonitorsFace Face = EHypermonitorsFace::Reading;
    /** Only on screens, for a graph. */
    UPROPERTY()
    TArray<float> History;
    /** Something to send and redraw. */
    bool DiffersFrom(const FHypermonitorsRow &Other) const;
    static bool Differ(const TArray<FHypermonitorsRow> &A, const TArray<FHypermonitorsRow> &B);
    /** Puts back the rows that hardly changed, or one that did would send the small changes of all the others along. */
    static void Settle(TArray<FHypermonitorsRow> &Now, const TArray<FHypermonitorsRow> &Old);
};

/** What a Handheld Monitor was pointed at. */
USTRUCT()
struct HYPERMONITORS_API FHypermonitorsScan
{
    GENERATED_BODY()
    /** None: it isn't scanning. */
    UPROPERTY()
    TSubclassOf<AFGBuildable> Building;
    /** What it reads. Kind None: there is nothing to read. */
    UPROPERTY()
    FHypermonitorsRow Row;
    /** Its other numbers. */
    UPROPERTY()
    TArray<FHypermonitorsReading> More;
    /** Of a screen: its title and what it lists. */
    UPROPERTY()
    bool bScreen = false;
    UPROPERTY()
    FHypermonitorsScreenSettings Screen;
    UPROPERTY()
    TArray<FHypermonitorsRow> Listed;
    /** Still counting: a belt's first seconds. */
    UPROPERTY()
    bool bMeasuring = false;
    UPROPERTY()
    bool bPinned = false;
    /** It couldn't be pinned: no room left. */
    UPROPERTY()
    bool bFull = false;
    bool DiffersFrom(const FHypermonitorsScan &Other) const;
};

UCLASS()
class HYPERMONITORS_API UHypermonitorsSensorClipboard : public UFGFactoryClipboardSettings
{
    GENERATED_BODY()
  public:
    UPROPERTY()
    FHypermonitorsSensorSettings Settings; // the name is not pasted
    UPROPERTY()
    EHypermonitorsKind Kind = EHypermonitorsKind::None; // what it was attached to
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
    UPROPERTY()
    TArray<FHypermonitorsTile> Tiles;
};

/** All text about readings, made on the client in the player's language. */
namespace HypermonitorsText
{
HYPERMONITORS_API FText NetworkName(const FString &Network);
/** What it is on, short: "Item Spawner", without the "Hyper" that every mod of the series puts in front. Empty without a building. */
HYPERMONITORS_API FText Machine(const FHypermonitorsReading &Reading);
/** The first line: the player's name for it or for the building, else the building. */
HYPERMONITORS_API FText Title(const FString &Name, const FHypermonitorsReading &Reading);
/** Under the title: which building if a name hides that, what it moves, and its route. */
HYPERMONITORS_API FText Subject(const FString &Name, const FHypermonitorsReading &Reading);
/** Is it doing its job: "Running · 98% of 780 items/min". */
HYPERMONITORS_API FText Summary(const FHypermonitorsReading &Reading);
/** All in one line, for lists and windows: the player's name for it, or "Pipeline Mk.2, Fuel". */
HYPERMONITORS_API FText Name(const FString &Name, const FHypermonitorsReading &Reading);
/** "600 m³/min", "30 MW", "1,200 / 2,400" (storage), "Ready" (IsState). */
HYPERMONITORS_API FText Value(const FHypermonitorsReading &Reading);
/** Number and unit only, for alarm boxes, totals and the graph. */
HYPERMONITORS_API FText Amount(const FHypermonitorsReading &Reading, float Value);
/** What the number is: "Fuel use", "Efficiency". */
HYPERMONITORS_API FText Metric(const FHypermonitorsReading &Reading);
HYPERMONITORS_API FText Unit(const FHypermonitorsReading &Reading);
/** The second line: item, status, MW, fill, time to empty... whichever apply, joined with " · ". */
HYPERMONITORS_API FText Detail(const FHypermonitorsReading &Reading, bool bSubject = true); // false: without what Subject says
HYPERMONITORS_API FText Status(const FHypermonitorsReading &Reading);
/** Rows added up per item and unit (Kind + Item), biggest group first; a group of one is left out. */
HYPERMONITORS_API TArray<FHypermonitorsRow> Totals(const TArray<FHypermonitorsRow> &Rows);
} // namespace HypermonitorsText
