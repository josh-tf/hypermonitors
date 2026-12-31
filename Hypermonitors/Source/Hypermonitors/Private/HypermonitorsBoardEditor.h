#pragma once
// The Board layout's editor: the screen in small, with tiles to drag about, and pieces to drag onto it. Client only.
#include "HypermonitorsBoard.h"
#include "HypermonitorsFaces.h"
#include "HypermonitorsStyle.h"
#include "Input/DragAndDrop.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SCompoundWidget.h"

/** A new tile on its way to the board. */
class FHypermonitorsDrag : public FDragDropOperation
{
  public:
    DRAG_DROP_OPERATOR_TYPE(FHypermonitorsDrag, FDragDropOperation)
    FHypermonitorsTile Tile;
};

/** Something to add: click it, or drag it onto the board. */
class SHypermonitorsPiece : public SCompoundWidget
{
  public:
    SLATE_BEGIN_ARGS(SHypermonitorsPiece) {}
        SLATE_DEFAULT_SLOT(FArguments, Content)
        SLATE_ARGUMENT(FHypermonitorsTile, Tile)
        SLATE_EVENT(FSimpleDelegate, OnClicked)
    SLATE_END_ARGS()

    void Construct(const FArguments &Args)
    {
        Tile = Args._Tile;
        OnClicked = Args._OnClicked;
        ChildSlot[HypermonitorsUi::Surface(Args._Content.Widget, TAttribute<FSlateColor>::CreateLambda([this] {
            return FSlateColor(HypermonitorsUi::ButtonGrey * (IsHovered() ? 1.5f : 1.f));
        }), FMargin(10, 5))];
        SetCursor(EMouseCursor::GrabHand);
    }
    virtual FReply OnMouseButtonDown(const FGeometry &, const FPointerEvent &Event) override
    {
        return Event.GetEffectingButton() == EKeys::LeftMouseButton ? FReply::Handled().DetectDrag(SharedThis(this), EKeys::LeftMouseButton) : FReply::Unhandled();
    }
    virtual FReply OnMouseButtonDoubleClick(const FGeometry &Geometry, const FPointerEvent &Event) override { return OnMouseButtonDown(Geometry, Event); }
    virtual FReply OnMouseButtonUp(const FGeometry &, const FPointerEvent &Event) override
    {
        if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
            return FReply::Unhandled();
        OnClicked.ExecuteIfBound();
        return FReply::Handled();
    }
    virtual FReply OnDragDetected(const FGeometry &, const FPointerEvent &) override
    {
        const TSharedRef<FHypermonitorsDrag> Drag = MakeShared<FHypermonitorsDrag>();
        Drag->Tile = Tile;
        return FReply::Handled().BeginDragDrop(Drag);
    }

  private:
    FHypermonitorsTile Tile;
    FSimpleDelegate OnClicked;
};

/** The screen in small. Holds the tiles as edited. */
class SHypermonitorsBoard : public SCompoundWidget
{
#if WITH_DEV_AUTOMATION_TESTS
    friend class FHypermonitorsWikiCaptureTest;
#endif
    using FTile = FHypermonitorsTile;

  public:
    SLATE_BEGIN_ARGS(SHypermonitorsBoard) {}
        SLATE_ARGUMENT(TArray<FHypermonitorsTile>, Tiles)
        SLATE_ARGUMENT(FIntPoint, Grid)
        /** The face without its title, in pixels; and how wide it is drawn here. */
        SLATE_ARGUMENT(FVector2D, Area)
        SLATE_ARGUMENT(float, Width)
        /** Another tile was selected, or none; or the selected one went. */
        SLATE_EVENT(FSimpleDelegate, OnSelected)
    SLATE_END_ARGS()

    void Construct(const FArguments &Args)
    {
        Tiles = Args._Tiles;
        Grid = Args._Grid;
        Area = Args._Area;
        Shrink = Args._Width / Area.X;
        OnSelected = Args._OnSelected;
        ChildSlot[SNew(SBox).WidthOverride(Args._Width).HeightOverride(float(Area.Y * Shrink)).Clipping(EWidgetClipping::ClipToBounds)
            [SNew(SDPIScaler).DPIScale(float(Shrink))[SAssignNew(Content, SBox).Visibility(EVisibility::HitTestInvisible)]]];
    }

    const TArray<FTile> &GetTiles() const { return Tiles; }
    const FTile *GetSelected() const { return Tiles.IsValidIndex(Selected) ? &Tiles[Selected] : nullptr; }
    bool Has(int32 Id) const { return Find(Id) != INDEX_NONE; }
    /** The last thing didn't fit. */
    bool IsFull() const { return bFull; }
    bool CanUndo() const { return Before.Num() > 0; }

    /** The sensors' newest readings. */
    void ShowRows(TArray<FHypermonitorsRow> InRows, bool bInAlarmsFirst)
    {
        Rows = MoveTemp(InRows);
        bAlarmsFirst = bInAlarmsFirst;
        Redraw();
    }
    void Add(const FTile &Tile)
    {
        TArray<FTile> Next = Tiles;
        if (HypermonitorsBoard::Add(Next, Grid, Tile))
            Take(MoveTemp(Next), Tiles.Num());
        else
            bFull = true;
    }
    void RemoveSensor(int32 Id) { Remove(Find(Id)); }
    void RemoveSelected() { Remove(Selected); }
    void Replace(TArray<FTile> Next) { Take(MoveTemp(Next), INDEX_NONE); }
    /** Typing is undone in one go. */
    void Edit(TFunctionRef<void(FTile &)> Change, bool bTyped = false)
    {
        if (!Tiles.IsValidIndex(Selected))
            return;
        if (!(bTyped && bTyping))
            Remember();
        bTyping = bTyped;
        Change(Tiles[Selected]);
        Redraw();
    }
    void Undo()
    {
        if (Before.IsEmpty())
            return;
        Tiles = Before.Pop();
        bTyping = bFull = false;
        Select(INDEX_NONE);
        Redraw();
    }

    virtual FReply OnMouseButtonDown(const FGeometry &Geometry, const FPointerEvent &Event) override
    {
        if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
            return FReply::Unhandled();
        const FVector2D At = PlaceAt(Geometry, Event);
        const int32 Hit = TileAt(At);
        Select(Hit);
        if (Hit == INDEX_NONE)
            return FReply::Handled();
        const FIntRect Is = HypermonitorsBoard::Place(Tiles[Hit]);
        bSizing = OnCorner(Is, At);
        Grab = bSizing ? FVector2D(Is.Max) - At : At - FVector2D(Is.Min);
        Ghost = Is;
        bGhostFits = true;
        bDragging = true;
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    virtual FReply OnMouseMove(const FGeometry &Geometry, const FPointerEvent &Event) override
    {
        if (!bDragging || !Tiles.IsValidIndex(Selected))
            return FReply::Unhandled();
        const FVector2D At = PlaceAt(Geometry, Event);
        const FIntRect Is = HypermonitorsBoard::Place(Tiles[Selected]);
        FIntRect To = Is;
        if (bSizing)
            for (int32 Axis = 0; Axis < 2; ++Axis)
                To.Max[Axis] = FMath::Clamp(FMath::RoundToInt32((At + Grab)[Axis]), Is.Min[Axis] + 1, Grid[Axis]);
        else
            To = Within(At - Grab, Is.Size());
        if (To != Ghost)
        {
            Ghost = To;
            TArray<FTile> Next = Tiles;
            bGhostFits = HypermonitorsBoard::Put(Next, Grid, Selected, To);
            Invalidate(EInvalidateWidgetReason::Paint);
        }
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry &, const FPointerEvent &Event) override
    {
        if (!bDragging || Event.GetEffectingButton() != EKeys::LeftMouseButton)
            return FReply::Unhandled();
        bDragging = false;
        TArray<FTile> Next = Tiles;
        if (Tiles.IsValidIndex(Selected) && Ghost != HypermonitorsBoard::Place(Tiles[Selected]) && HypermonitorsBoard::Put(Next, Grid, Selected, Ghost))
            Take(MoveTemp(Next), Selected);
        Invalidate(EInvalidateWidgetReason::Paint);
        return FReply::Handled().ReleaseMouseCapture();
    }
    virtual void OnMouseCaptureLost(const FCaptureLostEvent &) override { bDragging = false; }
    virtual FCursorReply OnCursorQuery(const FGeometry &Geometry, const FPointerEvent &Event) const override
    {
        const FVector2D At = PlaceAt(Geometry, Event);
        const int32 Hit = TileAt(At);
        return FCursorReply::Cursor(Hit == INDEX_NONE                                              ? EMouseCursor::Default
                                    : OnCorner(HypermonitorsBoard::Place(Tiles[Hit]), At) ? EMouseCursor::ResizeSouthEast
                                                                                          : EMouseCursor::GrabHand);
    }

    virtual FReply OnDragOver(const FGeometry &Geometry, const FDragDropEvent &Event) override
    {
        const auto Drag = Event.GetOperationAs<FHypermonitorsDrag>();
        if (!Drag)
            return FReply::Unhandled();
        const FVector2D At = PlaceAt(Geometry, Event);
        const int32 Known = Drag->Tile.Kind == EHypermonitorsTile::Sensor ? Find(Drag->Tile.Id) : INDEX_NONE;
        bGhostFits = false;
        for (const FIntPoint &Size : Known == INDEX_NONE ? HypermonitorsBoard::Sizes(Drag->Tile.Kind, Grid) : TArray<FIntPoint>{HypermonitorsBoard::Place(Tiles[Known]).Size()})
        {
            Ghost = Within(At - FVector2D(Size) / 2., Size);
            TArray<FTile> Next = Tiles;
            bGhostFits = Known == INDEX_NONE ? HypermonitorsBoard::IsFree(Tiles, Grid, Ghost) : HypermonitorsBoard::Put(Next, Grid, Known, Ghost);
            if (bGhostFits)
                break;
        }
        bDropping = true;
        Invalidate(EInvalidateWidgetReason::Paint);
        return FReply::Handled();
    }
    virtual void OnDragLeave(const FDragDropEvent &) override
    {
        bDropping = false;
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    virtual FReply OnDrop(const FGeometry &Geometry, const FDragDropEvent &Event) override
    {
        const auto Drag = Event.GetOperationAs<FHypermonitorsDrag>();
        if (!Drag)
            return FReply::Unhandled();
        OnDragOver(Geometry, Event);
        bDropping = false;
        if (!bGhostFits)
            return FReply::Handled();
        TArray<FTile> Next = Tiles;
        int32 At = Drag->Tile.Kind == EHypermonitorsTile::Sensor ? Find(Drag->Tile.Id) : INDEX_NONE;
        if (At == INDEX_NONE)
        {
            At = Next.Add(Drag->Tile);
            HypermonitorsBoard::Set(Next[At], Ghost);
        }
        else
            HypermonitorsBoard::Put(Next, Grid, At, Ghost);
        Take(MoveTemp(Next), At);
        return FReply::Handled();
    }

    virtual int32 OnPaint(const FPaintArgs &Args, const FGeometry &Geometry, const FSlateRect &Clip, FSlateWindowElementList &Out, int32 Layer, const FWidgetStyle &Style, bool bEnabled) const override
    {
        using namespace HypermonitorsUi;
        const FSlateBrush *White = FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox"));
        const FVector2D Step = StepOf(Geometry), Size = Geometry.GetLocalSize();
        const auto Fill = [&](int32 On, const FVector2D &At, const FVector2D &Of, const FLinearColor &Color) {
            FSlateDrawElement::MakeBox(Out, On, Geometry.ToPaintGeometry(FVector2f(Of), FSlateLayoutTransform(FVector2f(At))), White, ESlateDrawEffect::None, Color);
        };
        const auto Outline = [&](int32 On, const FIntRect &Of, const FLinearColor &Color, double Thick) {
            const FVector2D A = FVector2D(Of.Min) * Step, B = FVector2D(Of.Size()) * Step;
            Fill(On, A, FVector2D(B.X, Thick), Color);
            Fill(On, A, FVector2D(Thick, B.Y), Color);
            Fill(On, A + FVector2D(0., B.Y - Thick), FVector2D(B.X, Thick), Color);
            Fill(On, A + FVector2D(B.X - Thick, 0.), FVector2D(Thick, B.Y), Color);
        };
        Fill(Layer, FVector2D::ZeroVector, Size, Face);
        for (int32 X = 0; X <= Grid.X; ++X)
            Fill(Layer + 1, FVector2D(FMath::Min(X * Step.X, Size.X - 1.), 0.), FVector2D(1., Size.Y), Hex(TEXT("2B2E33")));
        for (int32 Y = 0; Y <= Grid.Y; ++Y)
            Fill(Layer + 1, FVector2D(0., FMath::Min(Y * Step.Y, Size.Y - 1.)), FVector2D(Size.X, 1.), Hex(TEXT("2B2E33")));
        int32 Top = SCompoundWidget::OnPaint(Args, Geometry, Clip, Out, Layer + 2, Style, bEnabled) + 1;
        if (Tiles.IsValidIndex(Selected))
        {
            const FIntRect Of = HypermonitorsBoard::Place(Tiles[Selected]);
            Outline(Top, Of, Orange, 3.);
            Fill(Top, FVector2D(Of.Max) * Step - FVector2D(Corner, Corner), FVector2D(Corner, Corner), Orange);
        }
        if (bDragging || bDropping)
        {
            const FLinearColor Color = bGhostFits ? Green : Red;
            Fill(++Top, FVector2D(Ghost.Min) * Step, FVector2D(Ghost.Size()) * Step, Color.CopyWithNewOpacity(.25f));
            Outline(++Top, Ghost, Color, 3.);
        }
        return Top;
    }

  private:
    static constexpr double Corner = 14.;
    FVector2D StepOf(const FGeometry &Geometry) const { return FVector2D(Geometry.GetLocalSize()) / FVector2D(Grid); }
    /** The cursor, in places of the grid. */
    FVector2D PlaceAt(const FGeometry &Geometry, const FPointerEvent &Event) const { return FVector2D(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) / StepOf(Geometry); }
    FIntRect Within(const FVector2D &At, const FIntPoint &Size) const
    {
        const FIntPoint Min(FMath::Clamp(FMath::RoundToInt32(At.X), 0, Grid.X - Size.X), FMath::Clamp(FMath::RoundToInt32(At.Y), 0, Grid.Y - Size.Y));
        return FIntRect(Min, Min + Size);
    }
    /** Easier to hit than it is drawn. */
    bool OnCorner(const FIntRect &Of, const FVector2D &At) const
    {
        const FVector2D Off = (FVector2D(Of.Max) - At) * Area * Shrink / FVector2D(Grid);
        return Off.X < Corner * 1.5 && Off.Y < Corner * 1.5;
    }
    int32 TileAt(const FVector2D &At) const
    {
        const FIntPoint In(FMath::FloorToInt32(At.X), FMath::FloorToInt32(At.Y));
        return Tiles.IndexOfByPredicate([&In](const FTile &Each) { return HypermonitorsBoard::Place(Each).Contains(In); });
    }
    int32 Find(int32 Id) const
    {
        return Tiles.IndexOfByPredicate([Id](const FTile &Each) { return Each.Kind == EHypermonitorsTile::Sensor && Each.Id == Id; });
    }
    void Remove(int32 Index)
    {
        if (!Tiles.IsValidIndex(Index))
            return;
        TArray<FTile> Next = Tiles;
        Next.RemoveAt(Index);
        Take(MoveTemp(Next), INDEX_NONE);
    }
    void Remember()
    {
        Before.Add(Tiles);
        if (Before.Num() > 50)
            Before.RemoveAt(0);
    }
    void Take(TArray<FTile> Next, int32 Select_)
    {
        Remember();
        Tiles = MoveTemp(Next);
        bTyping = bFull = false;
        Select(Select_);
        Redraw();
    }
    void Select(int32 Index)
    {
        Selected = Index;
        bTyping = false;
        OnSelected.ExecuteIfBound();
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    void Redraw()
    {
        // A list sends no graphs: a level line stands in for one the screen doesn't show yet.
        TArray<FHypermonitorsRow> Now = Rows;
        for (FHypermonitorsRow &Row : Now)
            if (Row.History.Num() < 2)
                Row.History.Init(Row.Reading.Value, 60);
        const TSharedPtr<FHypermonitorsFaces> Old = MoveTemp(Faces); // the old content points at its brushes until it is replaced
        Faces = MakeShared<FHypermonitorsFaces>();
        int32 Pages = 1;
        Content->SetContent(Faces->Board(Tiles, Now, Grid, Area, bAlarmsFirst, 0, Pages));
    }

    TArray<FTile> Tiles;
    TArray<TArray<FTile>> Before;
    TArray<FHypermonitorsRow> Rows;
    FIntPoint Grid = FIntPoint(1, 1);
    FVector2D Area = FVector2D(1., 1.), Grab = FVector2D::ZeroVector;
    double Shrink = 1.;
    int32 Selected = INDEX_NONE;
    FIntRect Ghost;
    bool bGhostFits = false, bDragging = false, bSizing = false, bDropping = false, bTyping = false, bFull = false, bAlarmsFirst = true;
    FSimpleDelegate OnSelected;
    TSharedPtr<SBox> Content;
    TSharedPtr<FHypermonitorsFaces> Faces;
};
