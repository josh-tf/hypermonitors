#include "HypermonitorsHologram.h"
#include "AbstractInstanceManager.h"
#include "Buildables/FGBuildableConveyorBelt.h"
#include "Buildables/FGBuildableConveyorLift.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildablePipelineAttachment.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionComponent.h"
#include "HypermonitorsBuildings.h"

namespace HypermonitorsPlacing
{
// Steeper than 45 degrees is a wall; for a pipe, the same turns the panel to its side.
constexpr double Steep = 0.7;
// Kept in from the ends of belts and pipes, so it stays off the joint and the machine behind it.
constexpr float EndMargin = 60.f;
constexpr double PipeRadius = 78., Grid = 50.;
// The sensor's foot on a belt: the edge, at the height of the top.
const FVector BeltEdge(0., 95., 10.);

bool CanAttach(const AFGBuildable *Building)
{
    return Building && !Building->IsA<AFGBuildableConveyorLift>() && AHypermonitorsSensor::KindOf(Building) != EHypermonitorsKind::None;
}

/** The point on the grid of the building's own axes nearest to Point, without leaving the surface. */
FVector OnGrid(const AFGBuildable &Building, const FVector &Point, const FVector &Normal)
{
    const FTransform &Axes = Building.GetActorTransform();
    const FVector Local = Axes.InverseTransformPositionNoScale(Point);
    return Point + FVector::VectorPlaneProject(Axes.TransformVectorNoScale(Local.GridSnap(Grid) - Local), Normal);
}

/** Has a body with sides to line things up on: not a belt, pipe, pump or pole. */
bool IsMachine(const AFGBuildable *Building) { return Building && Building->IsA<AFGBuildableFactory>() && !Building->IsA<AFGBuildablePipelineAttachment>(); }

/** Where a line meets Building's own collision, past anything else in its way. */
bool Meets(const AFGBuildable &Building, FVector From, const FVector &To, FHitResult &Hit)
{
    UWorld *World = Building.GetWorld();
    AAbstractInstanceManager *Instances = AAbstractInstanceManager::GetInstanceManager(World);
    const FVector Along = (To - From).GetSafeNormal();
    FCollisionQueryParams Params;
    Params.bReturnFaceIndex = false;
    for (int32 Try = 0; Try < 8 && ((To - From) | Along) > 0.; ++Try)
    {
        if (!World->LineTraceSingleByChannel(Hit, From, To, AHypermonitorsSensorHologram::BuildGunChannel, Params))
            return false;
        // Most machines' bodies belong to the instance manager, as the build gun finds them too.
        const AActor *Owner = Hit.GetActor();
        if (FInstanceHandle Handle; Instances && Owner == Instances && Instances->ResolveHit(Hit, Handle))
            Owner = Handle.GetOwner();
        if (Owner == &Building)
            return true;
        if (Owner && Owner != Instances)
            Params.AddIgnoredActor(Owner);
        From = Hit.ImpactPoint + Along; // instances can't be ignored one by one
    }
    return false;
}

// The middle of a panel over a port: its lower edge is then 2.8 m up, as on the game's own signs over ports.
constexpr double OverBelt = 215., OverPipe = 145., PortReach = 120.;

/** At the usual height these have a rail, lamp or gap that their collision leaves out, by more than 20 cm. Measured on the models
 *  of 22 buildings with ports; every other port is within 20. Buildings made from these (Hypermachines') count too. */
double HeightOver(const AFGBuildable &Building, const UFGConnectionComponent &Port, bool bPipe)
{
    struct FOdd
    {
        const TCHAR *Class;
        bool bPipe;
        const TCHAR *Port; // how its name starts
        double Height;
    };
    static const FOdd Odd[] = {
        {TEXT("Build_OilRefinery_C"), false, TEXT(""), 225.}, {TEXT("Build_Blender_C"), false, TEXT(""), 235.}, {TEXT("Build_ManufacturerMk1_C"), false, TEXT("Output"), 165.},
        {TEXT("Build_WaterPump_C"), true, TEXT(""), 190.},   {TEXT("Build_GeneratorNuclear_C"), true, TEXT(""), 135.},
    };
    for (const UClass *Class = Building.GetClass(); Class && Class != AFGBuildable::StaticClass(); Class = Class->GetSuperClass())
        for (const FOdd &Each : Odd)
            if (Each.bPipe == bPipe && Class->GetName().Equals(Each.Class) && Port.GetName().StartsWith(Each.Port))
                return Each.Height;
    return bPipe ? OverPipe : OverBelt;
}

/** How far along Way from Middle a panel there must be to clear Building: whatever is furthest out behind it. Looks Reach out and back. */
bool Front(const AFGBuildable &Building, const FVector &Middle, const FVector &Way, double Reach, double &Out)
{
    const FVector Side = FVector::CrossProduct(FVector::UpVector, Way).GetSafeNormal(), Up = FVector::CrossProduct(Way, Side);
    bool bFound = false;
    FHitResult Hit;
    for (int32 X = -70; X <= 70; X += 10)
        for (int32 Z = -35; Z <= 35; Z += 10)
            if (const FVector Point = Middle + Side * X + Up * Z; Meets(Building, Point + Way * Reach, Point - Way * Reach, Hit) && !Hit.bStartPenetrating)
            {
                const double Here = (Hit.ImpactPoint - Middle) | Way;
                Out = bFound ? FMath::Max(Out, Here) : Here;
                bFound = true;
            }
    return bFound;
}
} // namespace HypermonitorsPlacing

UHypermonitorsCDTarget::UHypermonitorsCDTarget()
{
    if (!IsRunningDedicatedServer())
        mDisqfualifyingText = NSLOCTEXT("Hypermonitors", "AimAtTarget", "Aim at a belt, pipe, machine, storage or power pole");
}

UHypermonitorsCDSurface::UHypermonitorsCDSurface()
{
    if (!IsRunningDedicatedServer())
        mDisqfualifyingText = NSLOCTEXT("Hypermonitors", "AimAtSurface", "Aim at a wall, the side of a building or a floor");
}

AFGBuildable *AHypermonitorsSensorHologram::BuildingAt(const FHitResult &Hit)
{
    return Cast<AFGBuildable>(Hit.GetActor());
}

bool AHypermonitorsSensorHologram::OverPort(const AFGBuildable &Building, const FVector &Aim, FVector &At, FVector &Out)
{
    using namespace HypermonitorsPlacing;
    if (!IsMachine(&Building))
        return false;
    double Nearest = FMath::Square(PortReach);
    bool bFound = false;
    TInlineComponentArray<UFGConnectionComponent *> Ports(&Building);
    for (const UFGConnectionComponent *Port : Ports)
    {
        const bool bPipe = Port->IsA<UFGPipeConnectionComponentBase>();
        const FVector Way = Port->GetComponentRotation().Vector(), From = Port->GetComponentLocation(), To = Aim - From;
        if ((!bPipe && !Port->IsA<UFGFactoryConnectionComponent>()) || FMath::Abs(Way.Z) > .3 || FMath::Abs(To | Way) > 300.)
            continue;
        const double Up = HeightOver(Building, *Port, bPipe);
        const FVector Side = FVector::CrossProduct(FVector::UpVector, Way);
        const double Away = FMath::Square(To | Side) + FMath::Square(To.Z - FMath::Clamp(To.Z, 0., Up));
        if (Away >= Nearest)
            continue;
        // It rests on whatever is furthest out behind it.
        const FVector Middle = From + FVector(0., 0., Up);
        double Far = 0.;
        if (!Front(Building, Middle, Way, 300., Far))
            continue;
        Nearest = Away;
        At = Middle + Way * Far;
        Out = Way;
        bFound = true;
    }
    return bFound;
}

FVector AHypermonitorsSensorHologram::OnSurfaceGrid(const AFGBuildable &Building, const FVector &Aim, const FVector &Normal)
{
    using namespace HypermonitorsPlacing;
    if (!IsMachine(&Building))
        return Aim;
    const FVector Point = OnGrid(Building, Aim, Normal);
    FHitResult Hit;
    return Meets(Building, Point + Normal * 30., Point - Normal * 30., Hit) && (FVector(Hit.ImpactNormal) | Normal) > .9 ? FVector(Hit.ImpactPoint) : Aim;
}

FVector AHypermonitorsSensorHologram::InFront(const AFGBuildable &Building, const FVector &At, const FVector &Out)
{
    using namespace HypermonitorsPlacing;
    double Far = 0.;
    return IsMachine(&Building) && FMath::Abs(Out.Z) <= Steep && Front(Building, At, Out, MaxStandOff, Far) ? At + Out * FMath::Max(Far, 0.) : At;
}

void AHypermonitorsSensorHologram::BeginPlay()
{
    Super::BeginPlay();
    ShowMount();
}

// Anything solid: the game's own check would only say "invalid aim location" instead of our reason.
bool AHypermonitorsSensorHologram::IsValidHitResult(const FHitResult &Hit) const
{
    return Hit.IsValidBlockingHit();
}

bool AHypermonitorsSensorHologram::HasPanel() const
{
    return mBuildClass->GetDefaultObject<AHypermonitorsSensor>()->HasPanel();
}

int32 AHypermonitorsSensorHologram::GetRotationStep() const
{
    if (Cast<AFGBuildableConveyorBelt>(mSnappedBuilding))
        return 180;
    return Cast<AFGBuildablePipeline>(mSnappedBuilding) ? 45 : 15;
}

// Always places it, also where it can't be built: the hologram then shows the reason.
bool AHypermonitorsSensorHologram::TrySnapToActor(const FHitResult &Hit)
{
    using namespace HypermonitorsPlacing;
    AFGBuildable *Building = BuildingAt(Hit);
    mSnappedBuilding = CanAttach(Building) ? Building : nullptr;

    const AFGBuildableConveyorBelt *Belt = Cast<AFGBuildableConveyorBelt>(mSnappedBuilding);
    const AFGBuildablePipeline *Pipe = Cast<AFGBuildablePipeline>(mSnappedBuilding);
    FVector At = Hit.ImpactPoint;
    FQuat Turn;
    if (const USplineComponent *Spline = Belt ? Belt->GetSplineComponent() : Pipe ? Pipe->GetSplineComponent() : nullptr)
    {
        const float Length = Spline->GetSplineLength(), Margin = FMath::Min(EndMargin, Length / 2.f);
        const float Offset = FMath::Clamp(Spline->GetDistanceAlongSplineAtLocation(At, ESplineCoordinateSpace::World), Margin, Length - Margin);
        const FVector Along = Spline->GetDirectionAtDistanceAlongSpline(Offset, ESplineCoordinateSpace::World);
        const double Scroll = FMath::DegreesToRadians(ApplyScrollRotationTo(0.f));
        At = Spline->GetLocationAtDistanceAlongSpline(Offset, ESplineCoordinateSpace::World);
        Turn = FRotationMatrix::MakeFromXZ(Along, FVector::UpVector).ToQuat();
        bWall = false;
        if (Belt)
        {
            Turn = Turn * FQuat(FVector::ZAxisVector, Scroll);
            if (!HasPanel())
                At += Turn.RotateVector(BeltEdge);
        }
        else
        {
            Turn = Turn * FQuat(FVector::XAxisVector, Scroll);
            const FVector Out = Turn.GetAxisZ();
            // On a riser the panel over the pipe would lie on its side: hang the wall model on the pipe instead.
            bWall = HasPanel() && FMath::Abs(Along.Z) > Steep;
            if (bWall)
                Turn = FRotationMatrix::MakeFromYZ(Out, Along.Z < 0. ? -Along : Along).ToQuat();
            if (bWall || !HasPanel())
                At += Out * PipeRadius;
        }
    }
    else
    {
        const FRotator Facing = Building ? Building->GetActorRotation() : FRotator::ZeroRotator;
        FVector Out = Hit.ImpactNormal;
        if (mSnappedBuilding && !(HasPanel() && OverPort(*Building, At, At, Out)))
        {
            At = OnSurfaceGrid(*Building, At, Out);
            if (HasPanel())
                At = InFront(*Building, At, Out);
        }
        bWall = Out.Z <= Steep;
        if (!HasPanel())
            Turn = FRotationMatrix::MakeFromZX(Out, Facing.Vector()).ToQuat();
        else if (bWall)
            Turn = FRotationMatrix::MakeFromYZ(Out, Out.Z < -Steep ? Facing.Vector() : FVector::UpVector).ToQuat();
        else
            Turn = FRotator(0., ApplyScrollRotationTo(Facing.Yaw), 0.).Quaternion();
    }
    SetActorLocationAndRotation(At, Turn);
    ShowMount();
    return true;
}

void AHypermonitorsSensorHologram::ShowMount()
{
    if (Cast<AFGBuildableConveyorBelt>(mSnappedBuilding))
        Mount = EHypermonitorsMount::Belt;
    else if (bWall)
        Mount = EHypermonitorsMount::Wall;
    else
        Mount = Cast<AFGBuildablePipeline>(mSnappedBuilding) ? EHypermonitorsMount::Pipe : EHypermonitorsMount::Stand;

    if (!HasPanel())
        return;
    TInlineComponentArray<UStaticMeshComponent *> Meshes(this);
    for (EHypermonitorsMount How : {EHypermonitorsMount::Belt, EHypermonitorsMount::Pipe, EHypermonitorsMount::Wall, EHypermonitorsMount::Stand})
        for (UStaticMeshComponent *Mesh : Meshes)
            if (Mesh->GetFName() == AHypermonitorsSensor::MountComponent(How))
                Mesh->SetVisibility(How == Mount);
}

// On the server, and on the hologram a client keeps until the server answers.
void AHypermonitorsSensorHologram::PostConstructMessageDeserialization()
{
    Super::PostConstructMessageDeserialization();
    ShowMount();
}

void AHypermonitorsSensorHologram::CheckValidPlacement()
{
    Super::CheckValidPlacement();
    if (!HypermonitorsPlacing::CanAttach(mSnappedBuilding))
        AddConstructDisqualifier(UHypermonitorsCDTarget::StaticClass());
}

void AHypermonitorsSensorHologram::ConfigureActor(AFGBuildable *Building) const
{
    Super::ConfigureActor(Building);
    CastChecked<AHypermonitorsSensor>(Building)->Attach(mSnappedBuilding, Mount);
}

void AHypermonitorsScreenHologram::BeginPlay()
{
    Super::BeginPlay();
    ShowLegs();
}

bool AHypermonitorsScreenHologram::IsValidHitResult(const FHitResult &Hit) const
{
    return Hit.IsValidBlockingHit();
}

bool AHypermonitorsScreenHologram::TrySnapToActor(const FHitResult &Hit)
{
    using namespace HypermonitorsPlacing;
    AFGBuildable *Building = AHypermonitorsSensorHologram::BuildingAt(Hit);
    mSnappedBuilding = Building;
    const FVector Out = Hit.ImpactNormal;
    bStanding = Out.Z > Steep;
    bNowhere = !bStanding && (!Building || Out.Z < -Steep);

    FVector At = Building ? OnGrid(*Building, Hit.ImpactPoint, Out) : FVector(Hit.ImpactPoint);
    FQuat Turn;
    if (bStanding)
    {
        // The legs reach 60 cm below the frame (docs/design.md, "Axes").
        At.Z += mBuildClass->GetDefaultObject<AHypermonitorsScreen>()->Size.Y / 2. + 60.;
        Turn = FRotator(0., ApplyScrollRotationTo(Building ? Building->GetActorRotation().Yaw : 0.), 0.).Quaternion();
    }
    else
        Turn = FRotationMatrix::MakeFromYZ(Out, FVector::UpVector).ToQuat();
    SetActorLocationAndRotation(At, Turn);
    ShowLegs();
    return true;
}

void AHypermonitorsScreenHologram::ShowLegs()
{
    TInlineComponentArray<UStaticMeshComponent *> Meshes(this);
    for (UStaticMeshComponent *Mesh : Meshes)
        if (Mesh->GetFName() == AHypermonitorsScreen::LegsName)
            Mesh->SetVisibility(bStanding);
}

void AHypermonitorsScreenHologram::PostConstructMessageDeserialization()
{
    Super::PostConstructMessageDeserialization();
    ShowLegs();
}

void AHypermonitorsScreenHologram::CheckValidPlacement()
{
    Super::CheckValidPlacement();
    if (bNowhere)
        AddConstructDisqualifier(UHypermonitorsCDSurface::StaticClass());
}

void AHypermonitorsScreenHologram::ConfigureActor(AFGBuildable *Building) const
{
    Super::ConfigureActor(Building);
    CastChecked<AHypermonitorsScreen>(Building)->SetStanding(bStanding);
}
