#include "STitanAssetAuditWindow.h"
#include "AuditText.h"
#include "ContentBrowserModule.h"
#include "ContentBrowserDataSubsystem.h"
#include "Editor.h"
#include "IContentBrowserSingleton.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
constexpr EAuditStatus StatusOptions[]={EAuditStatus::Fail,EAuditStatus::Warn,EAuditStatus::Pass};
IContentBrowserSingleton& Browser(){ return FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get(); }

class STitanAuditRow : public SMultiColumnTableRow<FAuditRowPtr>
{
public:
    SLATE_BEGIN_ARGS(STitanAuditRow) {}
        SLATE_ARGUMENT(FAuditRowPtr,Item)
        SLATE_EVENT(FOnClicked,OnFix)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args,const TSharedRef<STableViewBase>& Owner)
    {
        Item=Args._Item; OnFix=Args._OnFix;
        SMultiColumnTableRow::Construct(FSuperRowType::FArguments().Padding(3),Owner);
    }
    TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override
    {
        FText Value;
        if (Column=="Fix")
        {
            if (Item->Fix==EAuditFix::None) return SNullWidget::NullWidget;
            return SNew(SButton).Text(AuditText::Fix()).OnClicked(OnFix);
        }
        if (Column=="Status") Value=FTitanAudit::DisplayStatus(Item->Status);
        else if (Column=="Rule") Value=FText::Format(AuditText::RuleNumber(),FText::AsCultureInvariant(FString::Printf(TEXT("%02d"),Item->Rule)));
        else if (Column=="Name") Value=FText::FromName(Item->Asset.AssetName);
        else if (Column=="Path") Value=FText::AsCultureInvariant(Item->Asset.GetObjectPathString());
        else Value=Item->Message;
        FSlateColor Color=FSlateColor::UseForeground();
        if (Column=="Status" && Item->Status!=EAuditStatus::Info) Color=Item->Status==EAuditStatus::Fail ? FLinearColor(1,.25f,.2f) :
            Item->Status==EAuditStatus::Warn ? FLinearColor(1,.72f,.18f) : FLinearColor(.3f,.88f,.5f);
        return SNew(STextBlock).Text(Value).ToolTipText(Value).Margin(FMargin(2,1)).ColorAndOpacity(Color).AutoWrapText(Column=="Message" || Column=="Name" || Column=="Path")
            .WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
    }
private:
    FAuditRowPtr Item;
    FOnClicked OnFix;
};
}

void STitanAssetAuditWindow::Construct(const FArguments&)
{
    Statuses.Add(MakeShared<FText>(AuditText::AllStatuses()));
    for (EAuditStatus Status : StatusOptions) Statuses.Add(MakeShared<FText>(FTitanAudit::DisplayStatus(Status)));
    Groups.Add(MakeShared<FText>(AuditText::AllCategories()));
    for (int32 Rule : {1,6,12,19}) Groups.Add(MakeShared<FText>(FTitanAudit::Category(Rule)));
    auto FilterCombo=[this](TArray<TSharedPtr<FText>>& Options,int32& Selected)
    {
        return SNew(SComboBox<TSharedPtr<FText>>).OptionsSource(&Options).InitiallySelectedItem(Options[Selected])
            .OnGenerateWidget_Lambda([](TSharedPtr<FText> V){return SNew(STextBlock).Text(*V);})
            .OnSelectionChanged_Lambda([this,&Options,&Selected](TSharedPtr<FText> V,ESelectInfo::Type){
                const int32 Index=Options.IndexOfByKey(V);
                if (Index!=INDEX_NONE) {Selected=Index;Filter();}
            })
            [SNew(STextBlock).Text_Lambda([&Options,&Selected](){return *Options[Selected];})];
    };
    auto Buttons=SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4,3));
    auto Button=[&](const FText& Label,TFunction<void()> Action,const FText& Hint=FText::GetEmpty())
    {
        Buttons->AddSlot()[SNew(SButton).Text(Label).ToolTipText(Hint)
            .OnClicked_Lambda([Action](){Action(); return FReply::Handled();})];
    };
    Button(AuditText::ScanPaths(),[this](){TArray<FString> P; PathBox->GetText().ToString().ParseIntoArray(P,TEXT(",")); Scan(P,{});});
    Buttons->AddSlot()[SNew(SButton)
        .Text_Lambda([this](){return IncludeLegacy ? AuditText::ScanAllLegacy() : AuditText::ScanAll();})
        .ToolTipText(AuditText::FullScanHint())
        .OnClicked_Lambda([this](){Scan({TEXT("/Game"),TEXT("/TEShaderLibrary"),TEXT("/TEWeatherSystem")},{}); return FReply::Handled();})];
    Button(AuditText::ScanFolders(),[this](){TArray<FString> P; Browser().GetSelectedPathViewFolders(P);
        for (FString& Path : P)
        {
            if (FTitanAudit::InScope(Path,IncludeLegacy)) continue;
            FString Internal;
            GEditor->GetEditorSubsystem<UContentBrowserDataSubsystem>()->TryConvertVirtualPath(Path,Internal);
            if (!Internal.IsEmpty()) Path=MoveTemp(Internal);
        }
        Scan(P,{});});
    Button(AuditText::SafeFixes(),[this](){Fix(Audit.Rows);});
    Button(AuditText::ExportReport(),[this](){
        FText Location;
        Notice=Audit.Export(Location) ? FText::Format(AuditText::Exported(),Location) : Location;
    },AuditText::ExportHint());
    ChildSlot[SNew(SBorder).Padding(8)[SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[SAssignNew(PathBox,SEditableTextBox).Text(FText::AsCultureInvariant(TEXT("/Game")))
            .HintText(AuditText::PathHint()).OnTextCommitted_Lambda([this](const FText& V,ETextCommit::Type T){
                if (T==ETextCommit::OnEnter) {TArray<FString> P; V.ToString().ParseIntoArray(P,TEXT(",")); Scan(P,{});}
            })]
        +SVerticalBox::Slot().AutoHeight()[SNew(SCheckBox)
            .IsChecked_Lambda([this](){return IncludeLegacy ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState S){IncludeLegacy=S==ECheckBoxState::Checked;})
            [SNew(STextBlock).Text(AuditText::IncludeLegacy())]]
        +SVerticalBox::Slot().AutoHeight()[Buttons]
        +SVerticalBox::Slot().AutoHeight().Padding(2,6)[SNew(STextBlock).Text_Lambda([this](){
            return FText::Format(AuditText::Summary(),
                Audit.Business[0]+Audit.Business[1]+Audit.Business[2],Audit.Business[0],Audit.Business[2],Audit.Business[1],Audit.Scanned,Audit.Total());}).AutoWrapText(true)]
        +SVerticalBox::Slot().AutoHeight()[SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6,2))
            +SWrapBox::Slot()[FilterCombo(Statuses,StatusFilter)]
            +SWrapBox::Slot()[FilterCombo(Groups,GroupFilter)]
            +SWrapBox::Slot()[SNew(SCheckBox)
                .IsChecked_Lambda([this](){return ShowManualInfo ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;})
                .OnCheckStateChanged_Lambda([this](ECheckBoxState S){ShowManualInfo=S==ECheckBoxState::Checked;Filter();})
                [SNew(STextBlock).Text(AuditText::ShowInfo())]]]
        +SVerticalBox::Slot().FillHeight(1)[SNew(SScrollBox).Orientation(Orient_Horizontal)
            +SScrollBox::Slot().VAlign(VAlign_Fill)[SNew(SBox).WidthOverride_Lambda([this](){
                return FOptionalSize(FMath::Max(560.f,float(GetCachedGeometry().GetLocalSize().X)-16.f));})
            [SAssignNew(List,SListView<FAuditRowPtr>).Tag("TitanAuditResults").ListItemsSource(&Visible)
            .OnGenerateRow(this,&STitanAssetAuditWindow::MakeRow)
            .OnMouseButtonDoubleClick_Lambda([](FAuditRowPtr R){if(R) Browser().SyncBrowserToAssets(TArray<FAssetData>{R->Asset});})
            .HeaderRow(SNew(SHeaderRow)
                +SHeaderRow::Column("Status").DefaultLabel(AuditText::Status()).FixedWidth(96)
                +SHeaderRow::Column("Rule").DefaultLabel(AuditText::Rule()).FixedWidth(72)
                +SHeaderRow::Column("Name").DefaultLabel(AuditText::Asset()).FillWidth(.23f)
                +SHeaderRow::Column("Path").DefaultLabel(AuditText::Path()).FillWidth(.35f)
                +SHeaderRow::Column("Message").DefaultLabel(AuditText::Finding()).FillWidth(.42f)
                +SHeaderRow::Column("Fix").DefaultLabel(AuditText::Action()).FixedWidth(66))]]]
        +SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text_Lambda([this](){return Notice;}).AutoWrapText(true)]
    ]];
}
void STitanAssetAuditWindow::Scan(TArray<FString> Folders,TArray<FAssetData> Assets)
{
    LastFolders=Folders; LastAssets=Assets; FixSummary=FText::GetEmpty();
    if (!Audit.Begin(Folders,Assets,Notice,IncludeLegacy)) { Filter(); return; }
    PathBox->SetText(FText::AsCultureInvariant(FString::Join(Folders,TEXT(","))));
    Notice=AuditText::Scanning();
    Filter();
    if (!Ticking)
    {
        Ticking=true;
        RegisterActiveTimer(0,FWidgetActiveTimerDelegate::CreateSP(this,&STitanAssetAuditWindow::Advance));
    }
}
EActiveTimerReturnType STitanAssetAuditWindow::Advance(double,float)
{
    const double End=FPlatformTime::Seconds()+.008;
    const int32 Start=Audit.Rows.Num();
    while (Audit.Pending() && FPlatformTime::Seconds()<End) Audit.Step();
    for (int32 I=Start;I<Audit.Rows.Num();++I) if (Accept(Audit.Rows[I])) Visible.Add(Audit.Rows[I]);
    List->RequestListRefresh();
    if (Audit.Pending()) return EActiveTimerReturnType::Continue;
    Ticking=false;
    if (Audit.Scanned) Notice=FixSummary.IsEmpty() ? AuditText::ScanComplete() : FText::Join(FText::AsCultureInvariant(TEXT(" ")),FixSummary,AuditText::ScanComplete());
    return EActiveTimerReturnType::Stop;
}
bool STitanAssetAuditWindow::Accept(const FAuditRowPtr& R) const
{
    return (ShowManualInfo || R->Status!=EAuditStatus::Info) &&
        (StatusFilter==0 || StatusOptions[StatusFilter-1]==R->Status) &&
        (GroupFilter==0 || GroupFilter==FTitanAudit::CategoryIndex(R->Rule)+1);
}
void STitanAssetAuditWindow::Filter()
{
    Visible.Reset();
    for (const auto& R : Audit.Rows) if (Accept(R)) Visible.Add(R);
    if (List) List->RequestListRefresh();
}
void STitanAssetAuditWindow::Fix(TArray<FAuditRowPtr> Targets)
{
    if (Audit.Pending()) {Notice=AuditText::FixNotReady();return;}
    int32 Fixed=0;
    FText Error,LastError;
    for (const auto& R : Targets)
    {
        if (R->Fix==EAuditFix::None) continue;
        if (FTitanAudit::ApplyFix(*R,Error)) ++Fixed;
        else LastError=Error;
    }
    if (Fixed) Scan(LastFolders,LastAssets);
    FixSummary=FText::Format(AuditText::FixSummary(),Fixed,LastError);
    Notice=FixSummary;
}
TSharedRef<ITableRow> STitanAssetAuditWindow::MakeRow(FAuditRowPtr Item,const TSharedRef<STableViewBase>& Owner)
{
    return SNew(STitanAuditRow,Owner).Item(Item).OnFix_Lambda([this,Item](){Fix({Item});return FReply::Handled();});
}
