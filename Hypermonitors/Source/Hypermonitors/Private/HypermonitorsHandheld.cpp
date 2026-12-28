#include "HypermonitorsHandheld.h"
#include "AbstractInstanceManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FGCharacterPlayer.h"
#include "FGHUD.h"
#include "FGInputSettings.h"
#include "FGItemCategory.h"
#include "FGPlayerController.h"
#include "HypermonitorsBuildings.h"
#include "HypermonitorsDisplay.h"
#include "HypermonitorsHologram.h"
#include "HypermonitorsParts.h"
#include "HypermonitorsSubsystem.h"
#include "HypermonitorsWidget.h"
#include "Input/FGEnhancedInputComponent.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

const FVector2D AHypermonitorsHandheld::DisplaySize(15., 10.);
const FVector AHypermonitorsHandheld::DisplayAt(0., 2.12, 8.6);
const FIntPoint AHypermonitorsHandheld::Grid(4, 4);
const TArray<FName> AHypermonitorsHandheld::HeldAs = {TEXT("mEquipMontage"), TEXT("mUnEquipMontage"), TEXT("mMontageBlendOutTime"), TEXT("m1PAnimClass"), TEXT("mSprintHeadBobCameraAnim"), TEXT("mIdlePoseAnimation"),
                                                      TEXT("mIdlePoseAnimation3p"), TEXT("mCrouchPoseAnimation3p"), TEXT("mSlidePoseAnimation3p"), TEXT("mAttachmentIdleAO"), TEXT("mAttachSocket"), TEXT("mArmAnimation")};

namespace
{
/** The model faces +Y with the hand at +X; the hand's socket wants it turned a quarter. */
constexpr float HandheldYaw = 90.f;
constexpr float HandheldRange = 500.f; // for the others to look over a shoulder
} // namespace

AHypermonitorsHandheld::AHypermonitorsHandheld()
{
    mEquipmentSlot = EEquipmentSlot::ES_ARMS;
    mArmAnimation = EArmEquipment::AE_Generic1Hand;
    mAttachSocket = TEXT("hand_rSocket");
    mNeedsDefaultEquipmentMappingContext = true;
    mDefaultEquipmentActions = uint8(EDefaultEquipmentAction::PrimaryFire | EDefaultEquipmentAction::SecondaryFire);
    if (!RootComponent)
        SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("HypermonitorsRoot")));
    Model = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ModelHandheld"));
    Model->SetupAttachment(RootComponent);
    Model->SetStaticMesh(HypermonitorsParts::Mesh(TEXT("Handheld")));
    Model->SetRelativeRotation(FRotator(0., HandheldYaw, 0.));
    Model->SetCollisionProfileName(TEXT("NoCollision"));
    Model->bSelfShadowOnly = true; // as the Object Scanner
}

void AHypermonitorsHandheld::SetUp()
{
    UClass *Scanner = LoadClass<AFGEquipment>(nullptr, TEXT("/Game/FactoryGame/Equipment/ObjectScanner/Equip_ObjectScanner.Equip_ObjectScanner_C"));
    if (!Scanner)
    {
        UE_LOG(LogHypermonitors, Error, TEXT("Could not load the Object Scanner; the Handheld Monitor is held without its pose"));
        return;
    }
    Scanner->AddToRoot(); // keeps what our defaults now point at
    GetMutableDefault<AHypermonitorsHandheld>()->HoldAs(Scanner->GetDefaultObject<AFGEquipment>());
}

void AHypermonitorsHandheld::HoldAs(const AFGEquipment *Other)
{
    for (const FName Name : HeldAs)
        if (const FProperty *Property = AFGEquipment::StaticClass()->FindPropertyByName(Name))
            Property->CopyCompleteValue_InContainer(this, Other);
        else
            UE_LOG(LogHypermonitors, Error, TEXT("The game's equipment has no %s any more"), *Name.ToString());
}

void AHypermonitorsHandheld::PostInitProperties()
{
    Super::PostInitProperties();
    if (!HasAnyFlags(RF_ClassDefaultObject))
        HoldAs(GetDefault<AHypermonitorsHandheld>());
}

void AHypermonitorsHandheld::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHypermonitorsHandheld, Rows);
    DOREPLIFETIME(AHypermonitorsHandheld, Settings);
    DOREPLIFETIME(AHypermonitorsHandheld, Tiles);
    DOREPLIFETIME(AHypermonitorsHandheld, Scanned);
    DOREPLIFETIME(AHypermonitorsHandheld, PinnedIds);
    DOREPLIFETIME(AHypermonitorsHandheld, PickedIds);
    DOREPLIFETIME(AHypermonitorsHandheld, LeftOut);
}

void AHypermonitorsHandheld::WasEquipped_Implementation()
{
    Super::WasEquipped_Implementation();
    if (HasAuthority())
        if (auto *Subsystem = AHypermonitorsSubsystem::Get(this))
        {
            Subsystem->Add(this);
            Subsystem->Sort();
            Rebuild();
        }
    Refresh();
}

void AHypermonitorsHandheld::WasUnEquipped_Implementation()
{
    if (HasAuthority())
        if (auto *Subsystem = AHypermonitorsSubsystem::Get(this))
            Subsystem->Remove(this);
    Target = nullptr;
    Reader = nullptr;
    Super::WasUnEquipped_Implementation();
}

void AHypermonitorsHandheld::EndPlay(const EEndPlayReason::Type Reason)
{
    if (HasAuthority())
        if (auto *Subsystem = AHypermonitorsSubsystem::Get(this))
            Subsystem->Remove(this);
    Super::EndPlay(Reason);
}

void AHypermonitorsHandheld::OnPostCameraModeChanged_Implementation(ECameraMode Mode)
{
    Super::OnPostCameraModeChanged_Implementation(Mode);
    Refresh();
}

void AHypermonitorsHandheld::HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction Action, EDefaultEquipmentActionEvent Event)
{
    Super::HandleDefaultEquipmentActionEvent(Action, Event);
    // Runs on the server too; both things start with what this player sees.
    const AFGCharacterPlayer *Holder = GetInstigatorCharacter();
    auto *Player = Holder && Holder->IsLocallyControlled() ? Cast<AFGPlayerController>(Holder->GetController()) : nullptr;
    if (!Player || Event != EDefaultEquipmentActionEvent::Pressed)
        return;
    if (Action == EDefaultEquipmentAction::PrimaryFire)
        AskScan(Aimed(), false);
    else if (Action == EDefaultEquipmentAction::SecondaryFire)
        if (auto *HUD = Cast<AFGHUD>(Player->GetHUD()))
            HUD->OpenInteractUI(UHypermonitorsDashboardWindow::StaticClass(), this);
}

void AHypermonitorsHandheld::AddEquipmentActionBindings()
{
    Super::AddEquipmentActionBindings();
    // The game's Reload key does nothing else with this in hand, and players can already rebind it.
    const AFGCharacterPlayer *Holder = GetInstigatorCharacter();
    auto *Input = Holder ? Cast<UEnhancedInputComponent>(Holder->InputComponent) : nullptr;
    const UFGInputSettings *Actions = UFGInputSettings::Get();
    const UInputAction *Reload = Actions ? Actions->GetInputActionForTag(FGameplayTag::RequestGameplayTag(TEXT("Input.Equipment.Reload"))).LoadSynchronous() : nullptr;
    if (!Input || !Reload)
    {
        UE_LOG(LogHypermonitors, Error, TEXT("Could not bind the Handheld Monitor's pin key to %s on %s"), *GetNameSafe(Reload), *GetNameSafe(Holder));
        return;
    }
    Input->RemoveBindingByHandle(PinBinding); // twice would pin and unpin
    PinBinding = Input->BindAction(Reload, ETriggerEvent::Started, this, &AHypermonitorsHandheld::OnPinKey).GetHandle();
}

void AHypermonitorsHandheld::OnPinKey()
{
    if (IsEquipped())
        AskScan(Scanned.Building ? nullptr : Aimed(), true);
}

void AHypermonitorsHandheld::AskScan(AFGBuildable *Building, bool bPin)
{
    const AFGCharacterPlayer *Holder = GetInstigatorCharacter();
    if (auto *Server = Holder ? UHypermonitorsRemoteCallObject::Of(Cast<APlayerController>(Holder->GetController())) : nullptr)
        Server->Server_Scan(Building, bPin);
}

AFGBuildable *AHypermonitorsHandheld::Aimed() const
{
    const AFGCharacterPlayer *Holder = GetInstigatorCharacter();
    const AController *Player = Holder ? Holder->GetController() : nullptr;
    if (!Player)
        return nullptr;
    FVector Eye;
    FRotator Way;
    Player->GetPlayerViewPoint(Eye, Way);
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(Holder);
    Params.AddIgnoredActor(this);
    FHitResult Hit;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Way.Vector() * ScanRange, AHypermonitorsSensorHologram::BuildGunChannel, Params))
        return nullptr;
    AActor *Found = Hit.GetActor();
    // Most machines' bodies belong to the instance manager.
    auto *Instances = AAbstractInstanceManager::GetInstanceManager(GetWorld());
    if (FInstanceHandle Handle; Instances && Found == Instances && Instances->ResolveHit(Hit, Handle))
        Found = Handle.GetOwner();
    return Cast<AFGBuildable>(Found);
}

void AHypermonitorsHandheld::Scan(AFGBuildable *Building, bool bPin)
{
    auto *Subsystem = AHypermonitorsSubsystem::Get(this);
    const AFGCharacterPlayer *Holder = GetInstigatorCharacter();
    if (!HasAuthority() || !Subsystem || !Holder)
        return;
    // Building comes from a client.
    if (Building && (!IsValid(Building) || Building->GetComponentsBoundingBox().ComputeSquaredDistanceToPoint(Holder->GetActorLocation()) > FMath::Square(1.5 * ScanRange)))
        Building = nullptr;
    if (Building || !bPin)
    {
        Target = Building;
        auto *Sensor = Cast<AHypermonitorsSensor>(Building);
        Reader = Sensor ? Sensor : Subsystem->ReaderOf(Building);
    }
    ScanEnds = GetWorld()->GetTimeSeconds() + ScanSeconds;
    bFull = bPin && Reader.IsValid() && !Subsystem->TogglePin(Holder->GetPlayerState(), Reader.Get());
    Rebuild();
}

FHypermonitorsScan AHypermonitorsHandheld::Look(const AFGBuildable *Building, const AHypermonitorsSensor *Reader)
{
    FHypermonitorsScan Out;
    if (!Building)
        return Out;
    Out.Building = Building->GetClass();
    if (const auto *Screen = Cast<AHypermonitorsScreen>(Building))
    {
        Out.bScreen = true;
        Out.Screen = Screen->GetSettings();
        Out.Listed = TArray<FHypermonitorsRow>(Screen->GetRows().GetData(), FMath::Min(Screen->GetRows().Num(), MaxRows));
        for (FHypermonitorsRow &Row : Out.Listed)
            Row.History.Reset();
    }
    else if (Reader)
    {
        Out.Row = Reader->ToRow();
        Out.Row.Face = EHypermonitorsFace::Reading;
        Out.More = Reader->Others();
        Out.bMeasuring = Reader->IsCounting();
    }
    return Out;
}

void AHypermonitorsHandheld::Rebuild()
{
    auto *Subsystem = AHypermonitorsSubsystem::Get(this);
    const AFGCharacterPlayer *Holder = GetInstigatorCharacter();
    FHypermonitorsPins *Mine = HasAuthority() && Subsystem && Holder ? Subsystem->DashboardOf(Holder->GetPlayerState()) : nullptr;
    if (!Mine)
        return;
    if (AHypermonitorsScreen::Renew(Mine->Tiles))
        ++Mine->Revision;
    if (Target.IsValid() && GetWorld()->GetTimeSeconds() >= ScanEnds)
        Target = nullptr;
    if (!Target.IsValid())
        Reader = nullptr;
    TArray<int32> Ids, Others;
    for (const AHypermonitorsSensor *Sensor : Mine->Shown())
        Ids.Add(Sensor->SessionId);
    for (const AHypermonitorsSensor *Sensor : Mine->Sensors)
        if (IsValid(Sensor))
            Others.Add(Sensor->SessionId);
    int32 More = 0;
    TArray<FHypermonitorsRow> Now = AHypermonitorsScreen::List(*Subsystem, Mine->Settings, Mine->Sensors, Mine->Tiles, Rows, SortedAt, MaxRows, More);
    FHypermonitorsScan Seen = Look(Target.Get(), Reader.Get());
    Seen.bPinned = Reader.IsValid() && Ids.Contains(Reader->SessionId);
    Seen.bFull = bFull && Seen.Building;
    if (Revision == Mine->Revision && Ids == PinnedIds && Others == PickedIds && More == LeftOut && !Seen.DiffersFrom(Scanned) && !FHypermonitorsRow::Differ(Now, Rows))
        return;
    if (Revision != Mine->Revision)
        SortedAt = -AHypermonitorsScreen::SortSeconds;
    Revision = Mine->Revision;
    Settings = Mine->Settings;
    Tiles = Mine->Tiles;
    PinnedIds = MoveTemp(Ids);
    PickedIds = MoveTemp(Others);
    LeftOut = More;
    FHypermonitorsRow::Settle(Now, Rows);
    Rows = MoveTemp(Now);
    Scanned = MoveTemp(Seen);
    ForceNetUpdate();
    Refresh();
}

void AHypermonitorsHandheld::Refresh()
{
    if (GetNetMode() == NM_DedicatedServer || !HasActorBegunPlay())
        return;
    // Seen by the player who holds it, everything in the hand is bent for the field of view, by the materials.
    const bool bFirst = IsLocalInstigator() && GetInstigatorCameraMode() == ECameraMode::ECM_FirstPerson;
    const auto Material = [bFirst](const FString &Name) { return HypermonitorsParts::Asset<UMaterialInterface>(TEXT("MI_HypermonitorsHandheld") + Name + (bFirst ? TEXT("1P") : TEXT(""))); };
    const bool bBad = Rows.ContainsByPredicate([](const FHypermonitorsRow &Row) { return Row.Reading.Alarm != EHypermonitorsAlarm::None; });
    for (const auto &[Slot, Name] : {TPair<FName, FString>(TEXT("factory"), TEXT("Body")), TPair<FName, FString>(TEXT("light"), bBad ? TEXT("Bad") : Rows.IsEmpty() ? TEXT("Off") : TEXT("Good"))})
        if (UMaterialInterface *Found = Material(Name))
            Model->SetMaterialByName(Slot, Found);
    if (!Display)
    {
        const FRotator Turn(0., HandheldYaw, 0.);
        Display = UHypermonitorsDisplay::Make(this, Turn.RotateVector(DisplayAt), HandheldYaw, DisplaySize, HandheldRange);
    }
    if (!Display)
        return;
    if (UMaterialInterface *Screen = Material(TEXT("Screen")); Screen && Display->GetMaterial(0) != Screen)
        Display->SetMaterial(0, Screen);
    Display->ShowHandheld(Settings, Rows, Tiles, Grid, PinnedIds.Num(), LeftOut, Scanned);
}

void UHypermonitorsHandheldDescriptor::Setup(UTexture2D *Small, UTexture2D *Big)
{
    mEquipmentClass = AHypermonitorsHandheld::StaticClass();
    mDisplayName = NSLOCTEXT("Hypermonitors", "ItemHandheld", "Handheld Monitor");
    mDescription = NSLOCTEXT("Hypermonitors", "ItemHandheldDescription",
                             "Scans what you point it at, and shows your sensors wherever you are. Pin what you want to see, and lay it out as you like.");
    mStackSize = EStackSize::SS_ONE;
    mCachedStackSize = 1; // the game works it out only for items loaded from an asset; ours would stay at -1
    mForm = EResourceForm::RF_SOLID;
    mSmallIcon = Small;
    mPersistentBigIcon = Big;
    mConveyorMesh = HypermonitorsParts::Mesh(TEXT("HandheldItem"));
    if (UClass *Hands = LoadClass<UFGItemCategory>(nullptr, TEXT("/Game/FactoryGame/Resource/ItemCategories/Cat_Hands.Cat_Hands_C")))
    {
        Hands->AddToRoot();
        mCategory = Hands;
    }
}

UHypermonitorsHandheldRecipe::UHypermonitorsHandheldRecipe()
{
    mManufactoringDuration = 20.f;
    mProducedIn = {TSoftClassPtr<UObject>(FSoftObjectPath(TEXT("/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkshopComponent.BP_WorkshopComponent_C")))};
}
