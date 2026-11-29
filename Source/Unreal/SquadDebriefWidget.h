#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "SquadDebriefTypes.h"
#include "SquadGameState.h"
#include "SquadDebriefWidget.generated.h"

class ASquadGameState;
class UTextBlock;
class UWidget;
class UVerticalBox;

/**
 * Match progression graph for the debrief (GDD §11.4): each team's score over time, kills and captures marked on
 * the scoring team's line, and a strip below showing who held the Victory Points. Drawn with Slate elements; the
 * lines draw themselves in over the first moments after it appears.
 */
UCLASS()
class UNREAL_API USquadScoreGraph : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetData(const FMatchDebrief& InDebrief, ESquadTeam InLocalTeam);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FMatchDebrief Debrief;
	ESquadTeam LocalTeam = ESquadTeam::Allies;
	double RevealStart = 0.0;
	FSlateBrush WhiteBrush;

	/** Team score at a time, interpolated between samples. */
	float ScoreAt(int32 TeamIndex, float Time) const;
};

/**
 * The end-of-match debrief (GDD §11.4), built in C++ with the SquadUI style kit. Shows the result and how it was
 * reached, each team's points by source, the progression graph, every squad's kills, team kills, losses, captures,
 * kill points and ELO change, and the restart countdown. "Hide report" folds it away to look at the battlefield.
 *
 * ASquadHUD creates it on each client once ASquadGameState's debrief has arrived.
 */
UCLASS()
class UNREAL_API USquadDebriefWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Call before AddToViewport: the tree is built from this on first show. */
	void Init(const ASquadGameState& GameState, ESquadTeam InLocalTeam, int32 InLocalSquadId);

	/** The report is showing (not folded away with "Hide report"): the canvas HUD stays out of its way. */
	bool IsReportShown() const { return !bReportHidden; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	UWidget* BuildHeader();
	UWidget* BuildScoreCard(ESquadTeam Team);
	UWidget* BuildGraphPanel();
	UWidget* BuildSquadTable(ESquadTeam Team);
	UWidget* BuildSquadRow(const FSquadDebriefRecord* Record, bool bHeader);

	UFUNCTION()
	void OnToggleReport();

	UFUNCTION()
	void OnReturnToLobby();

	FMatchDebrief Debrief;
	ESquadTeam LocalTeam = ESquadTeam::Allies;
	int32 LocalSquadId = 0;
	ESquadTeam WinningTeam = ESquadTeam::Allies;
	EVictoryReason VictoryReason = EVictoryReason::None;
	bool bDraw = false;
	float KillPoints[2] = { 0.f, 0.f };
	float VPPoints[2] = { 0.f, 0.f };
	int32 FinalScore[2] = { 0, 0 };
	float ReceivedTime = 0.f;

	UPROPERTY() TObjectPtr<UWidget> ReportBody;
	UPROPERTY() TObjectPtr<UWidget> Backdrop;
	UPROPERTY() TObjectPtr<UTextBlock> ToggleLabel;
	UPROPERTY() TObjectPtr<UTextBlock> FooterText;
	UPROPERTY() TObjectPtr<UTextBlock> AlliedScoreText;
	UPROPERTY() TObjectPtr<UTextBlock> AxisScoreText;

	bool bReportHidden = false;
	/** Seconds since the widget first ticked (score count-up). */
	float Age = 0.f;
};
