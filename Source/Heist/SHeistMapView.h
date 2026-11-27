#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

class AHeistPlayerController;
class UTexture2D;

/** One thing drawn on the map. */
struct FHeistMapMarker
{
	FVector2D World = FVector2D::ZeroVector;   // world XY (cm)
	FLinearColor Fill = FLinearColor::White;
	FLinearColor Ring = FLinearColor::Black;
	float Size = 12.f;
	bool bHollow = false;
	/** Pinned to the minimap's edge when out of range (objectives, the waypoint). */
	bool bClampToEdge = false;
	FText Label;
	/** Category shown in the legend ("Mission", "Side job", "Waypoint"). */
	FText Category;
	/** Draw order: higher on top. */
	int32 Priority = 0;
};

namespace HeistMap
{
	/** The objective, mission givers (available and locked), side-job givers and the waypoint. */
	void CollectMarkers(const AHeistPlayerController* PC, TArray<FHeistMapMarker>& Out);
}

/**
 * The city map, drawn from T_HeistMap and the map data actor. Used twice: as the minimap (centred on
 * Eli and turning with the camera, markers pinned to the edge) and as the full map (pan by dragging,
 * zoom with the wheel around the cursor, right-click to place or remove a waypoint, hover for names).
 */
class SHeistMapView : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SHeistMapView) : _bMinimap(false) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AHeistPlayerController>, Owner)
		SLATE_ARGUMENT(bool, bMinimap)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(300.f, 190.f); }
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override { HoverLocal = FVector2D(-1.f, -1.f); }
	virtual bool SupportsKeyboardFocus() const override { return !bMinimap; }

	/** Full map: centre the view on a world point (legend clicks). */
	void FocusOn(const FVector2D& World) { Center = World; }
	/** Full map zoom, screen pixels per metre. */
	void Zoom(float Factor) { PxPerMeter = FMath::Clamp(PxPerMeter * Factor, 0.12f, 4.f); }
	/** Dev check: right-click equivalent at a world point. */
	void DevToggleWaypoint(const FVector2D& World);

private:
	FVector2D WorldToLocal(const FGeometry& G, const FVector2D& World) const;
	FVector2D LocalToWorld(const FGeometry& G, const FVector2D& Local) const;
	FVector2D PlayerWorld() const;
	float ViewAngle() const;

	TWeakObjectPtr<AHeistPlayerController> Owner;
	bool bMinimap = false;
	TStrongObjectPtr<UTexture2D> MapTexture;
	FSlateBrush MapBrush;
	FVector2D Center = FVector2D::ZeroVector;
	float PxPerMeter = 0.6f;
	bool bDragging = false;
	FVector2D LastMouse = FVector2D::ZeroVector;
	FVector2D HoverLocal = FVector2D(-1.f, -1.f);
	mutable FVector2D RouteFrom = FVector2D(1e9f, 1e9f);
	mutable FVector2D RouteTo = FVector2D(1e9f, 1e9f);
	mutable TArray<FVector2D> Route;
};
