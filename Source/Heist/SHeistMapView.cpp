#include "SHeistMapView.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "HeistMap.h"
#include "HeistPlayerController.h"
#include "HeistStorySubsystem.h"
#include "HeistStyle.h"
#include "Rendering/DrawElements.h"

#define LOCTEXT_NAMESPACE "HeistMap"

namespace
{
	const TCHAR* MapTexturePath = TEXT("/Game/Art/UI/T_HeistMap.T_HeistMap");

	const FSlateBrush* Circle()
	{
		// A rounded box whose radius is always half its height: a true circle at any size.
		static FSlateBrush Brush = []()
		{
			FSlateBrush B;
			B.DrawAs = ESlateBrushDrawType::RoundedBox;
			B.TintColor = FSlateColor(FLinearColor::White);
			B.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
			B.OutlineSettings.Width = 0.f;
			return B;
		}();
		return &Brush;
	}

	FVector2D Rotate(const FVector2D& V, float Radians)
	{
		const float C = FMath::Cos(Radians), S = FMath::Sin(Radians);
		return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C);
	}
}

void HeistMap::CollectMarkers(const AHeistPlayerController* PC, TArray<FHeistMapMarker>& Out)
{
	Out.Reset();
	if (!PC) { return; }
	const AHeistMapData* Data = AHeistMapData::Get(PC->GetWorld());
	const UHeistStorySubsystem* Story = PC->GetStory();
	if (!Data || !Story) { return; }
	auto At = [Data](FName Id, FVector2D& OutWorld) -> bool
	{
		const FHeistMapPoint* P = Data->FindPoint(Id);
		if (P) { OutWorld = FVector2D(P->Location); }
		return P != nullptr;
	};
	auto CrewName = [Story](FName Id) -> FText
	{
		const FHeistCrewDef* D = Story->GetCrewDefs().FindByPredicate([Id](const FHeistCrewDef& C) { return C.Id == Id; });
		return D ? D->Name : FText::FromName(Id);
	};
	const FText MissionCat = LOCTEXT("CatMission", "Mission");
	const FText LockedCat = LOCTEXT("CatLocked", "Later");
	const FText SideCat = LOCTEXT("CatSide", "Side job");

	// The current objective, or the one person who offers the next mission.
	FVector2D W;
	if (const FHeistObjectiveStep* Step = Story->GetActiveStep())
	{
		if (At(Step->TargetId, W))
		{
			Out.Add({ W, HeistStyle::Turquoise, HeistStyle::White, 15.f, false, true, Step->Objective, MissionCat, 30 });
		}
	}
	const FName Giver = Story->GetAvailableGiver();
	if (!Giver.IsNone() && At(Giver, W))
	{
		const FHeistMissionDef* Next = Story->GetNextMission();
		Out.Add({ W, HeistStyle::Turquoise, HeistStyle::White, 15.f, false, true,
			FText::Format(LOCTEXT("GiverLabel", "{0}  ·  {1}"), CrewName(Giver), Next ? Next->Title : FText::GetEmpty()), MissionCat, 30 });
	}
	// Mission givers who have more to offer later: hollow grey, so you know who matters but not yet.
	TSet<FName> Seen;
	for (const FHeistMissionDef& M : Story->GetMissions())
	{
		if (M.GiverId.IsNone() || M.GiverId == Giver || Seen.Contains(M.GiverId) || Story->GetState().CompletedMissions.Contains(M.Id)) { continue; }
		if (const FHeistObjectiveStep* Step = Story->GetActiveStep(); Step && Step->TargetId == M.GiverId) { continue; }
		Seen.Add(M.GiverId);
		if (At(M.GiverId, W))
		{
			Out.Add({ W, HeistStyle::Black, HeistStyle::Grey, 11.f, true, false, FText::Format(LOCTEXT("LockedLabel", "{0} (not yet)"), CrewName(M.GiverId)), LockedCat, 5 });
		}
	}
	// Side jobs: white dots, any number at once.
	for (const FHeistMissionDef& S : Story->GetSideQuests())
	{
		if (Story->GetActiveSideQuest() == &S)
		{
			if (const FHeistObjectiveStep* Step = Story->GetActiveSideStep(); Step && At(Step->TargetId, W))
			{
				Out.Add({ W, HeistStyle::White, HeistStyle::Black, 12.f, false, true, FText::Format(LOCTEXT("SideStep", "{0}: {1}"), S.Title, Step->Objective), SideCat, 20 });
			}
			continue;
		}
		if (Story->IsSideQuestAvailable(S.Id) && At(S.GiverId, W))
		{
			Out.Add({ W, HeistStyle::White, HeistStyle::Black, 12.f, false, false, S.Title, SideCat, 15 });
		}
	}
	if (PC->HasWaypoint())
	{
		Out.Add({ PC->GetWaypoint(), HeistStyle::DeepRed, HeistStyle::White, 14.f, false, true, LOCTEXT("Waypoint", "Waypoint"), LOCTEXT("CatWaypoint", "Waypoint"), 40 });
	}
	Out.Sort([](const FHeistMapMarker& A, const FHeistMapMarker& B) { return A.Priority < B.Priority; });
}

void SHeistMapView::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	bMinimap = InArgs._bMinimap;
	PxPerMeter = bMinimap ? 1.1f : 0.55f;
	if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, MapTexturePath))
	{
		MapTexture.Reset(Tex);
		MapBrush.SetResourceObject(Tex);
		MapBrush.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
		MapBrush.DrawAs = ESlateBrushDrawType::Image;
	}
	Center = PlayerWorld();
}

FVector2D SHeistMapView::PlayerWorld() const
{
	const AHeistPlayerController* PC = Owner.Get();
	const APawn* P = PC ? PC->GetPawn() : nullptr;
	return P ? FVector2D(P->GetActorLocation()) : FVector2D::ZeroVector;
}

float SHeistMapView::ViewAngle() const
{
	// Minimap: the camera's facing points up the screen.
	if (!bMinimap) { return 0.f; }
	const AHeistPlayerController* PC = Owner.Get();
	const float Yaw = PC ? PC->GetControlRotation().Yaw : 0.f;
	return FMath::DegreesToRadians(-(Yaw + 90.f));
}

FVector2D SHeistMapView::WorldToLocal(const FGeometry& G, const FVector2D& World) const
{
	const FVector2D Mid = FVector2D(G.GetLocalSize()) * 0.5f;
	const FVector2D C = bMinimap ? PlayerWorld() : Center;
	return Mid + Rotate((World - C) / 100.f * PxPerMeter, ViewAngle());
}

FVector2D SHeistMapView::LocalToWorld(const FGeometry& G, const FVector2D& Local) const
{
	const FVector2D Mid = FVector2D(G.GetLocalSize()) * 0.5f;
	const FVector2D C = bMinimap ? PlayerWorld() : Center;
	return C + Rotate(Local - Mid, -ViewAngle()) / PxPerMeter * 100.f;
}

int32 SHeistMapView::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& MyCullingRect, FSlateWindowElementList& Out,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const AHeistPlayerController* PC = Owner.Get();
	const AHeistMapData* Data = PC ? AHeistMapData::Get(PC->GetWorld()) : nullptr;
	const FVector2D Size = FVector2D(G.GetLocalSize());
	Out.PushClip(FSlateClippingZone(G));

	// Water colour behind everything (the image edges are water too).
	FSlateDrawElement::MakeBox(Out, LayerId, G.ToPaintGeometry(), HeistStyle::Solid(), ESlateDrawEffect::None, FLinearColor::FromSRGBColor(FColor(9, 30, 34)));
	const float Angle = ViewAngle();
	if (Data && MapTexture.IsValid())
	{
		const FBox2D R = Data->WorldRect;
		const FVector2D MapPx = (R.Max - R.Min) / 100.f * PxPerMeter;
		const FVector2D C = bMinimap ? PlayerWorld() : Center;
		const FVector2D TopLeft = Size * 0.5f + (R.Min - C) / 100.f * PxPerMeter;
		// Rotate the image about the widget centre (the player, on the minimap).
		const FVector2D Pivot = (Size * 0.5f - TopLeft) / MapPx;
		FSlateDrawElement::MakeBox(Out, LayerId + 1,
			G.ToPaintGeometry(FVector2f(MapPx), FSlateLayoutTransform(FVector2f(TopLeft)), FSlateRenderTransform(FQuat2f(Angle)), FVector2f(Pivot)),
			&MapBrush, ESlateDrawEffect::None, FLinearColor::White);
	}

	// Route to the waypoint along the streets (recomputed when either end moves 15 m).
	if (Data && PC && PC->HasWaypoint())
	{
		const FVector2D From = PlayerWorld();
		const FVector2D To = PC->GetWaypoint();
		if (FVector2D::Distance(From, RouteFrom) > 1500.f || FVector2D::Distance(To, RouteTo) > 10.f)
		{
			Route = Data->Route(From, To);
			RouteFrom = From;
			RouteTo = To;
		}
		TArray<FVector2f> Pts;
		Pts.Add(FVector2f(WorldToLocal(G, From)));
		for (int32 i = 1; i < Route.Num(); ++i) { Pts.Add(FVector2f(WorldToLocal(G, Route[i]))); }
		FSlateDrawElement::MakeLines(Out, LayerId + 2, G.ToPaintGeometry(), Pts, ESlateDrawEffect::None, HeistStyle::DeepRed, true, bMinimap ? 4.f : 3.f);
	}

	// Markers (pinned to the minimap edge when off it), then the player arrow on top.
	TArray<FHeistMapMarker> Markers;
	HeistMap::CollectMarkers(PC, Markers);
	const FVector2D Mid = Size * 0.5f;
	const FHeistMapMarker* Hovered = nullptr;
	FVector2D HoveredAt;
	for (const FHeistMapMarker& M : Markers)
	{
		FVector2D P = WorldToLocal(G, M.World);
		const float Inset = M.Size * 0.6f + 4.f;
		const bool bOff = P.X < Inset || P.Y < Inset || P.X > Size.X - Inset || P.Y > Size.Y - Inset;
		if (bOff)
		{
			if (!bMinimap || !M.bClampToEdge) { continue; }
			const FVector2D Dir = P - Mid;
			const float T = FMath::Min(Dir.X != 0.f ? FMath::Abs((Mid.X - Inset) / Dir.X) : 1e9f, Dir.Y != 0.f ? FMath::Abs((Mid.Y - Inset) / Dir.Y) : 1e9f);
			P = Mid + Dir * FMath::Min(T, 1.f);
		}
		const float S = bOff ? M.Size * 0.75f : M.Size;
		FSlateDrawElement::MakeBox(Out, LayerId + 3, G.ToPaintGeometry(FVector2f(S + 4.f, S + 4.f), FSlateLayoutTransform(FVector2f(P - FVector2D(S + 4.f) * 0.5f))), Circle(), ESlateDrawEffect::None, M.Ring);
		FSlateDrawElement::MakeBox(Out, LayerId + 4, G.ToPaintGeometry(FVector2f(S, S), FSlateLayoutTransform(FVector2f(P - FVector2D(S) * 0.5f))), Circle(), ESlateDrawEffect::None,
			M.bHollow ? FLinearColor::FromSRGBColor(FColor(30, 33, 35)) : M.Fill);
		if (!bMinimap && HoverLocal.X >= 0.f && FVector2D::Distance(HoverLocal, P) < S)
		{
			Hovered = &M;
			HoveredAt = P;
		}
	}
	{
		// Player: a turquoise-edged white arrow pointing where Eli faces.
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		const FVector2D P = WorldToLocal(G, PlayerWorld());
		const float Facing = Pawn ? FMath::DegreesToRadians(Pawn->GetActorRotation().Yaw) + Angle : 0.f;
		const FVector2D F(FMath::Cos(Facing), FMath::Sin(Facing));
		const FVector2D Side(-F.Y, F.X);
		const float L = bMinimap ? 11.f : 10.f;
		TArray<FVector2f> Tri = { FVector2f(P + F * L), FVector2f(P - F * L * 0.6f + Side * L * 0.7f), FVector2f(P - F * L * 0.25f), FVector2f(P - F * L * 0.6f - Side * L * 0.7f), FVector2f(P + F * L) };
		FSlateDrawElement::MakeLines(Out, LayerId + 6, G.ToPaintGeometry(), Tri, ESlateDrawEffect::None, HeistStyle::Turquoise, true, 5.f);
		FSlateDrawElement::MakeLines(Out, LayerId + 7, G.ToPaintGeometry(), Tri, ESlateDrawEffect::None, HeistStyle::White, true, 2.5f);
	}

	// Full map: the name of whatever is under the cursor (a marker, else the nearest named place).
	if (!bMinimap && HoverLocal.X >= 0.f && Data)
	{
		FText Label;
		FVector2D At = HoverLocal;
		if (Hovered) { Label = Hovered->Label; At = HoveredAt; }
		else
		{
			const FVector2D CursorWorld = LocalToWorld(G, HoverLocal);
			float Best = 6000.f;   // within 60 m
			for (const FHeistMapPoint& P : Data->Points)
			{
				if (P.Kind != EHeistMapPointKind::Area || P.Name.IsEmpty()) { continue; }
				const float D = FVector2D::Distance(FVector2D(P.Location), CursorWorld);
				if (D < Best) { Best = D; Label = P.Name; }
			}
		}
		if (!Label.IsEmpty())
		{
			const FSlateFontInfo Font = HeistStyle::Font("Bold", 13);
			const FVector2D TextSize = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Label, Font);
			const FVector2D Box = TextSize + FVector2D(16.f, 8.f);
			const FVector2D Pos = At + FVector2D(14.f, -Box.Y - 6.f);
			FSlateDrawElement::MakeBox(Out, LayerId + 8, G.ToPaintGeometry(FVector2f(Box), FSlateLayoutTransform(FVector2f(Pos))), HeistStyle::Solid(), ESlateDrawEffect::None, HeistStyle::Black.CopyWithNewOpacity(0.85f));
			FSlateDrawElement::MakeText(Out, LayerId + 9, G.ToPaintGeometry(FVector2f(TextSize), FSlateLayoutTransform(FVector2f(Pos + FVector2D(8.f, 4.f)))), Label, Font, ESlateDrawEffect::None, HeistStyle::White);
		}
	}
	Out.PopClip();
	return LayerId + 10;
}

void SHeistMapView::DevToggleWaypoint(const FVector2D& World)
{
	AHeistPlayerController* PC = Owner.Get();
	if (!PC) { return; }
	if (PC->HasWaypoint() && FVector2D::Distance(PC->GetWaypoint(), World) < 2500.f) { PC->ClearWaypoint(); }
	else { PC->SetWaypoint(World); }
}

FReply SHeistMapView::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bMinimap) { return FReply::Unhandled(); }
	const FVector2D Local = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	if (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		// Right-click: a waypoint here, or remove the one under the cursor (within 12 px).
		AHeistPlayerController* PC = Owner.Get();
		if (PC && PC->HasWaypoint() && FVector2D::Distance(WorldToLocal(MyGeometry, PC->GetWaypoint()), Local) < 12.f) { PC->ClearWaypoint(); }
		else if (PC) { PC->SetWaypoint(LocalToWorld(MyGeometry, Local)); }
		return FReply::Handled();
	}
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDragging = true;
		LastMouse = MouseEvent.GetScreenSpacePosition();
		return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this));
	}
	return FReply::Unhandled();
}

FReply SHeistMapView::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bDragging && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDragging = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Unhandled();
}

FReply SHeistMapView::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bMinimap) { return FReply::Unhandled(); }
	HoverLocal = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	if (bDragging)
	{
		const FVector2D Delta = (MouseEvent.GetScreenSpacePosition() - LastMouse) / MyGeometry.Scale;
		LastMouse = MouseEvent.GetScreenSpacePosition();
		Center -= Delta / PxPerMeter * 100.f;
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SHeistMapView::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bMinimap) { return FReply::Unhandled(); }
	// Zoom about the cursor: the world point under it stays put.
	const FVector2D Local = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	const FVector2D Before = LocalToWorld(MyGeometry, Local);
	Zoom(MouseEvent.GetWheelDelta() > 0.f ? 1.25f : 0.8f);
	const FVector2D After = LocalToWorld(MyGeometry, Local);
	Center += Before - After;
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
