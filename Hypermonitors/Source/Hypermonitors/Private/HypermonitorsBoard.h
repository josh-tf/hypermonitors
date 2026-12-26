#pragma once
// The Board layout's rules, on server and client: tiles sit on a grid and never overlap. The self-test covers them.
#include "HypermonitorsTypes.h"

namespace HypermonitorsBoard
{
using FTile = FHypermonitorsTile;

inline FIntRect Place(const FTile &Tile) { return FIntRect(Tile.X, Tile.Y, Tile.X + Tile.W, Tile.Y + Tile.H); }
inline bool Meet(const FIntRect &A, const FIntRect &B) { return A.Min.X < B.Max.X && B.Min.X < A.Max.X && A.Min.Y < B.Max.Y && B.Min.Y < A.Max.Y; }
inline void Set(FTile &Tile, const FIntRect &To)
{
    Tile.X = To.Min.X, Tile.Y = To.Min.Y;
    Tile.W = To.Width(), Tile.H = To.Height();
}
/** On the grid, with nothing there but, at most, tiles Except and AlsoExcept. */
inline bool IsFree(const TArray<FTile> &Tiles, const FIntPoint &Grid, const FIntRect &At, int32 Except = INDEX_NONE, int32 AlsoExcept = INDEX_NONE)
{
    // Tiles come from clients: compared so that no number can overflow.
    if (At.Min.X < 0 || At.Min.Y < 0 || At.Min.X >= Grid.X || At.Min.Y >= Grid.Y || At.Width() < 1 || At.Height() < 1 || At.Max.X > Grid.X || At.Max.Y > Grid.Y)
        return false;
    for (int32 Index = 0; Index < Tiles.Num(); ++Index)
        if (Index != Except && Index != AlsoExcept && Meet(Place(Tiles[Index]), At))
            return false;
    return true;
}
/** How big a new tile is: as wished, or smaller where there is no room. */
inline TArray<FIntPoint> Sizes(EHypermonitorsTile Kind, const FIntPoint &Grid)
{
    const bool bWide = Kind != EHypermonitorsTile::Sensor || Grid.Y == 1; // a strip's places are narrow
    const bool bHigh = Kind == EHypermonitorsTile::List || Kind == EHypermonitorsTile::Totals;
    return {FIntPoint(FMath::Min(Grid.X, bWide ? 4 : 2), FMath::Min(Grid.Y, bHigh ? 2 : 1)), FIntPoint(FMath::Min(Grid.X, 2), 1), FIntPoint(1, 1)};
}
/** The first free place, left to right and down. False on a full board. */
inline bool Add(TArray<FTile> &Tiles, const FIntPoint &Grid, FTile Tile)
{
    for (const FIntPoint &Size : Sizes(Tile.Kind, Grid))
        for (int32 Y = 0; Y + Size.Y <= Grid.Y; ++Y)
            for (int32 X = 0; X + Size.X <= Grid.X; ++X)
                if (const FIntRect At(X, Y, X + Size.X, Y + Size.Y); IsFree(Tiles, Grid, At))
                {
                    Set(Tile, At);
                    Tiles.Add(MoveTemp(Tile));
                    return true;
                }
    return false;
}
/** Moves or resizes one. Moved onto one other, they trade places if both fit. False, and nothing changed, where it can't go. */
inline bool Put(TArray<FTile> &Tiles, const FIntPoint &Grid, int32 Index, const FIntRect &To)
{
    if (!Tiles.IsValidIndex(Index))
        return false;
    const FIntRect From = Place(Tiles[Index]);
    if (!IsFree(Tiles, Grid, To, Index))
    {
        const int32 Other = To.Size() == From.Size() ? Tiles.IndexOfByPredicate([&](const FTile &Each) { return &Each != &Tiles[Index] && Meet(Place(Each), To); }) : INDEX_NONE;
        if (Other == INDEX_NONE || !IsFree(Tiles, Grid, To, Index, Other))
            return false;
        const FIntRect Back(From.Min, From.Min + Place(Tiles[Other]).Size());
        if (Meet(Back, To) || !IsFree(Tiles, Grid, Back, Index, Other))
            return false;
        Set(Tiles[Other], Back);
    }
    Set(Tiles[Index], To);
    return true;
}
/** What a client sent, or a save held: only tiles that fit, each sensor once. */
inline void Clean(TArray<FTile> &Tiles, const FIntPoint &Grid)
{
    TArray<FTile> Kept;
    for (FTile &Tile : Tiles)
    {
        Tile.Clean();
        const bool bFits = Tile.W >= 1 && Tile.H >= 1 && Tile.W <= Grid.X && Tile.H <= Grid.Y && Tile.X >= 0 && Tile.Y >= 0 && Tile.X <= Grid.X - Tile.W && Tile.Y <= Grid.Y - Tile.H;
        if (bFits && IsFree(Kept, Grid, Place(Tile)) && !(Tile.Kind == EHypermonitorsTile::Sensor && Kept.ContainsByPredicate([&Tile](const FTile &Each) {
                return Each.Kind == EHypermonitorsTile::Sensor && Each.Id == Tile.Id;
            })))
            Kept.Add(MoveTemp(Tile));
    }
    Tiles = MoveTemp(Kept);
}
/** A full board of these sensors, as big as they go, under a heading for each network if there are several. What doesn't fit is left out. */
inline TArray<FTile> Arrange(const TArray<FHypermonitorsRow> &Rows, const FIntPoint &Grid)
{
    TArray<TArray<const FHypermonitorsRow *>> Groups;
    for (const FHypermonitorsRow &Row : Rows)
    {
        auto *Group = Groups.FindByPredicate([&Row](const auto &Each) { return Each[0]->Network == Row.Network; }); // FString compares without case, as networks do
        (Group ? *Group : Groups.AddDefaulted_GetRef()).Add(&Row);
    }
    int32 Height = 1, Across = Grid.X, Spare = 0, Lines = 0;
    bool bHeads = false;
    const auto Fits = [&](bool bWith, int32 InHeight, int32 InAcross) {
        int32 Needs = 0;
        for (const auto &Group : Groups)
            Needs += FMath::DivideAndRoundUp(Group.Num(), InAcross);
        const int32 Left = Grid.Y - Needs * InHeight - (bWith ? Groups.Num() : 0);
        if (Left < 0)
            return false;
        bHeads = bWith, Height = InHeight, Across = InAcross, Spare = Left, Lines = Needs;
        return true;
    };
    const auto Biggest = [&](bool bWith) {
        for (int32 Try = Grid.Y; Try > 0; --Try) // a reading is twice as wide as high
            if (Fits(bWith, Try, FMath::Max(1, Grid.X / (2 * Try))))
                return true;
        return Fits(bWith, 1, Grid.X);
    };
    if (!(Groups.Num() > 1 && Biggest(true)))
        Biggest(false);
    TArray<FTile> Out;
    int32 Y = 0, Line = 0;
    for (const auto &Group : Groups)
    {
        if (bHeads)
        {
            FTile &Head = Out.AddDefaulted_GetRef();
            Head.Kind = EHypermonitorsTile::Heading;
            Head.Text = HypermonitorsText::NetworkName(Group[0]->Network).ToString();
            Set(Head, FIntRect(0, Y, Grid.X, Y + 1));
            ++Y;
        }
        for (int32 First = 0; First < Group.Num(); First += Across, ++Line)
        {
            const int32 Count = FMath::Min(Across, Group.Num() - First), Tall = Height + (Lines ? Spare / Lines + (Line < Spare % Lines) : 0);
            if (Y + Tall > Grid.Y)
                return Out;
            for (int32 At = 0, X = 0; At < Count; ++At)
            {
                const int32 Wide = FMath::Min(Grid.X / Count + (At < Grid.X % Count), 4 * Tall);
                FTile &Tile = Out.AddDefaulted_GetRef();
                Tile.Id = Group[First + At]->Id;
                Set(Tile, FIntRect(X, Y, X + Wide, Y + Tall));
                X += Wide;
            }
            Y += Tall;
        }
    }
    return Out;
}
} // namespace HypermonitorsBoard
