#pragma once
#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "HypermonitorsTypes.h"
#include "Subsystem/ModSubsystem.h"
#include "HypermonitorsSubsystem.generated.h"

class AHypermonitorsScreen;
class AHypermonitorsSensor;

/** Server only: every sensor and screen, and the two timers that keep them up to date. */
UCLASS()
class HYPERMONITORS_API AHypermonitorsSubsystem : public AModSubsystem
{
    GENERATED_BODY()
  public:
    AHypermonitorsSubsystem();
    virtual void BeginPlay() override;
    static AHypermonitorsSubsystem *Get(const UObject *Context);
    /** From BeginPlay and EndPlay. A sensor or screen inside a Blueprint Designer registers too: it works there as anywhere. */
    void Add(AHypermonitorsSensor *Sensor);
    void Remove(AHypermonitorsSensor *Sensor);
    void Add(AHypermonitorsScreen *Screen) { Screens.AddUnique(Screen); }
    void Remove(AHypermonitorsScreen *Screen) { Screens.Remove(Screen); }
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
    UPROPERTY(Transient)
    TArray<TObjectPtr<AHypermonitorsSensor>> Sensors;
    UPROPERTY(Transient)
    TArray<TObjectPtr<AHypermonitorsScreen>> Screens;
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
    /** In parts of at most RowsPerPart, since one message can only be so big. */
    UFUNCTION(Client, Reliable)
    void Client_Directory(const TArray<FHypermonitorsRow> &Part, bool bFirst, bool bLast);
    UFUNCTION(Client, Reliable)
    void Client_History(AHypermonitorsSensor *Sensor, const TArray<float> &History);

    static constexpr int32 RowsPerPart = 50;
    /** The last full list. */
    TArray<FHypermonitorsRow> Directory;
    FSimpleMulticastDelegate OnDirectory;
    DECLARE_MULTICAST_DELEGATE_TwoParams(FOnHistory, AHypermonitorsSensor *, const TArray<float> &);
    FOnHistory OnHistory;

  private:
    TArray<FHypermonitorsRow> Incoming;
    UPROPERTY(Replicated)
    bool mForceNetField_UHypermonitorsRemoteCallObject = false;
};
