#pragma once
#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "FGSaveInterface.h"
#include "HypermonitorsTypes.h"
#include "Subsystem/ModSubsystem.h"
#include "HypermonitorsSubsystem.generated.h"

class AFGBuildable;
class AHypermonitorsHandheld;
class AHypermonitorsScreen;
class AHypermonitorsSensor;

/** What a player's Handheld Monitor shows: the pinned sensors in order, a network's while none is pinned, or a Board. */
USTRUCT()
struct HYPERMONITORS_API FHypermonitorsPins
{
    GENERATED_BODY()
    /** The game saves it, and gives it back to the player who joins again. */
    UPROPERTY(SaveGame)
    TObjectPtr<class APlayerState> Player;
    UPROPERTY(SaveGame)
    TArray<TObjectPtr<AHypermonitorsSensor>> Sensors;
    UPROPERTY(SaveGame)
    FHypermonitorsScreenSettings Settings;
    /** The Board layout; kept while another one is chosen. */
    UPROPERTY(SaveGame)
    TArray<FHypermonitorsTile> Tiles;
    int32 Revision = 0; // goes up with each change, so a handheld knows when to send it
    FHypermonitorsPins() { Settings.bAllNetworks = true; }
    /** Those on the Board, or the pinned ones. */
    TArray<AHypermonitorsSensor *> Shown() const;
};

/** Server only: every sensor and screen, and the two timers that keep them up to date. */
UCLASS()
class HYPERMONITORS_API AHypermonitorsSubsystem : public AModSubsystem, public IFGSaveInterface
{
    GENERATED_BODY()
  public:
    AHypermonitorsSubsystem();
    virtual void BeginPlay() override;
    virtual bool ShouldSave_Implementation() const override { return true; } // the pins
    static AHypermonitorsSubsystem *Get(const UObject *Context);
    /** From BeginPlay and EndPlay. A sensor or screen inside a Blueprint Designer registers too: it works there as anywhere. */
    void Add(AHypermonitorsSensor *Sensor);
    void Remove(AHypermonitorsSensor *Sensor);
    void Add(AHypermonitorsScreen *Screen) { Screens.AddUnique(Screen); }
    void Remove(AHypermonitorsScreen *Screen) { Screens.Remove(Screen); }
    /** While held. */
    void Add(AHypermonitorsHandheld *Handheld) { Handhelds.AddUnique(Handheld); }
    void Remove(AHypermonitorsHandheld *Handheld) { Handhelds.Remove(Handheld); }
    /** Without the sensors that are gone. */
    TArray<AHypermonitorsSensor *> PinsOf(const APlayerState *Player) const;
    /** Made at the first call. Null without a player. */
    FHypermonitorsPins *DashboardOf(APlayerState *Player);
    void Arrange(APlayerState *Player, FHypermonitorsScreenSettings Settings, const TArray<int32> &Ids, TArray<FHypermonitorsTile> Tiles = {});
    /** Onto the dashboard, or off it. False when it is full. */
    bool TogglePin(APlayerState *Player, AHypermonitorsSensor *Sensor);
    /** By any player. */
    bool IsPinned(const AHypermonitorsSensor *Sensor) const;
    /** What reads this building: a sensor on it, or else a probe, made if need be. Null if there is nothing to read. */
    AHypermonitorsSensor *ReaderOf(AFGBuildable *Building);
    class AHypermonitorsProbe *Probe(AFGBuildable *Building);
    AHypermonitorsSensor *Find(int32 Id) const;
    /** By network and name: sorted before each round of screens and each directory. */
    const TArray<TObjectPtr<AHypermonitorsSensor>> &GetSensors() const { return Sensors; }
    void Sort();
    static constexpr float SampleSeconds = 0.5f;
    static constexpr float ScreenSeconds = 1.f;

  private:
    friend struct FHypermonitorsSelfTest;
    void SampleAll();
    void RebuildAll();
    /** Takes away the probes nobody needs, or whose building is gone. */
    void Prune();
    /** Now, so a change shows at once. */
    void RebuildHandhelds();
    UPROPERTY(Transient)
    TArray<TObjectPtr<AHypermonitorsSensor>> Sensors;
    UPROPERTY(Transient)
    TArray<TObjectPtr<AHypermonitorsProbe>> Probes;
    UPROPERTY(Transient)
    TArray<TObjectPtr<AHypermonitorsScreen>> Screens;
    UPROPERTY(Transient)
    TArray<TObjectPtr<AHypermonitorsHandheld>> Handhelds;
    UPROPERTY(SaveGame)
    TArray<FHypermonitorsPins> Pins;
    int32 NextId = 1;
    FTimerHandle SampleTimer, ScreenTimer;
};

/** One per player: carries settings to the server, and lists and histories back to the window that asked. */
UCLASS(NotBlueprintable)
class HYPERMONITORS_API UHypermonitorsRemoteCallObject : public UFGRemoteCallObject
{
    GENERATED_BODY()
  public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    static UHypermonitorsRemoteCallObject *Of(const class APlayerController *Player);
    UFUNCTION(Server, Reliable)
    void Server_ConfigureSensor(AHypermonitorsSensor *Sensor, FHypermonitorsSensorSettings Settings);
    UFUNCTION(Server, Reliable)
    void Server_ConfigureScreen(AHypermonitorsScreen *Screen, FHypermonitorsScreenSettings Settings, const TArray<int32> &Picked, const TArray<FHypermonitorsTile> &Tiles);
    /** Answered with OnDirectory: every sensor there is, by network and name. */
    UFUNCTION(Server, Reliable)
    void Server_RequestDirectory();
    UFUNCTION(Server, Reliable)
    void Server_RequestHistory(AHypermonitorsSensor *Sensor);
    /** By session id, as a far sensor isn't there on a client. Answered with OnHistoryOf. */
    UFUNCTION(Server, Reliable)
    void Server_RequestHistoryOf(int32 Id);
    /** What this player's Handheld Monitor shows. */
    UFUNCTION(Server, Reliable)
    void Server_ConfigureHandheld(FHypermonitorsScreenSettings Settings, const TArray<int32> &Picked, const TArray<FHypermonitorsTile> &Tiles);
    UFUNCTION(Server, Reliable)
    void Server_TogglePin(int32 Id);
    /** AHypermonitorsHandheld::Scan, of the one in this player's hand. */
    UFUNCTION(Server, Reliable)
    void Server_Scan(AFGBuildable *Building, bool bPin);
    /** In parts of at most RowsPerPart, since one message can only be so big. */
    UFUNCTION(Client, Reliable)
    void Client_Directory(const TArray<FHypermonitorsRow> &Part, bool bFirst, bool bLast);
    UFUNCTION(Client, Reliable)
    void Client_History(AHypermonitorsSensor *Sensor, const TArray<float> &History);
    UFUNCTION(Client, Reliable)
    void Client_HistoryOf(int32 Id, const TArray<float> &History, float Below, float Above);

    static constexpr int32 RowsPerPart = 50;
    /** The last full list. */
    TArray<FHypermonitorsRow> Directory;
    FSimpleMulticastDelegate OnDirectory;
    DECLARE_MULTICAST_DELEGATE_TwoParams(FOnHistory, AHypermonitorsSensor *, const TArray<float> &);
    FOnHistory OnHistory;
    DECLARE_MULTICAST_DELEGATE_FourParams(FOnHistoryOf, int32, const TArray<float> &, float, float);
    FOnHistoryOf OnHistoryOf;

  private:
    class APlayerState *Asker() const;
    TArray<FHypermonitorsRow> Incoming;
    UPROPERTY(Replicated)
    bool mForceNetField_UHypermonitorsRemoteCallObject = false;
};
