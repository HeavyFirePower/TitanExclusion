#pragma once
#include "TitanAudit.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

class SEditableTextBox;
class STitanAssetAuditWindow : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STitanAssetAuditWindow) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&);
    void Scan(TArray<FString> Folders,TArray<FAssetData> Assets);
private:
    FTitanAudit Audit;
    TArray<FString> LastFolders;
    TArray<FAssetData> LastAssets;
    TSharedPtr<SEditableTextBox> PathBox;
    TSharedPtr<SListView<FAuditRowPtr>> List;
    TArray<FAuditRowPtr> Visible;
    TArray<TSharedPtr<FText>> Statuses,Groups;
    int32 StatusFilter=0,GroupFilter=0;
    FText Notice;
    bool Ticking=false;
    bool IncludeLegacy=false;
    bool ShowManualInfo=false;
    FText FixSummary;
    EActiveTimerReturnType Advance(double,float);
    void Filter();
    bool Accept(const FAuditRowPtr& Row) const;
    void Fix(TArray<FAuditRowPtr> Targets);
    TSharedRef<ITableRow> MakeRow(FAuditRowPtr Item,const TSharedRef<STableViewBase>& Owner);
};
