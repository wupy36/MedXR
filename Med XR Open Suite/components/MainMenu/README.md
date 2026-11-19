# MainMenu

The hub screen: a curved world-space panel at `xr-panel-distance` in a calm, neutral room. Top to bottom:

1. Title and prompt
2. Profile and settings (comfort: seated/standing, snap or smooth turn, handedness, haptic strength)
3. Mode switch
4. Module cards
5. A one-line input hint

**Flow:** point at a card → it lifts (hover) → trigger → it's selected and shows Start → Start → 0.4 s fade to `surface-000` → the module level loads → fade in. A wrist button in every module opens Pause → **Return to hub**.

**In Unreal:** make modules data-driven, so a third module is a new asset and no menu code changes:

```cpp
// MedXRModuleDef.h
UCLASS(BlueprintType)
class UMedXRModuleDef : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId("MedXRModule", GetFName()); }

    UPROPERTY(EditDefaultsOnly) FText DisplayName;
    UPROPERTY(EditDefaultsOnly) FText Description;
    UPROPERTY(EditDefaultsOnly) TSoftObjectPtr<UWorld> Level;
    UPROPERTY(EditDefaultsOnly) int32 EstMinutes = 15;
    UPROPERTY(EditDefaultsOnly) int32 StepCount = 5;
    UPROPERTY(EditDefaultsOnly) bool bLocked = false;
    UPROPERTY(EditDefaultsOnly) int32 SortOrder = 0;
};
```

Register `MedXRModule` under Project Settings → Asset Manager → Primary Asset Types (directory `/Game/Modules`). Then build the cards:

```cpp
void UMedXRHubWidget::NativeConstruct()
{
    Super::NativeConstruct();
    UAssetManager& AM = UAssetManager::Get();
    TArray<FPrimaryAssetId> Ids;
    AM.GetPrimaryAssetIdList(FPrimaryAssetType("MedXRModule"), Ids);
    AM.LoadPrimaryAssets(Ids, {}, FStreamableDelegate::CreateWeakLambda(this, [this, Ids]
    {
        TArray<UMedXRModuleDef*> Defs;
        for (const FPrimaryAssetId& Id : Ids)
            if (auto* D = UAssetManager::Get().GetPrimaryAssetObject<UMedXRModuleDef>(Id)) Defs.Add(D);
        Defs.Sort([](const UMedXRModuleDef& A, const UMedXRModuleDef& B) { return A.SortOrder < B.SortOrder; });
        for (UMedXRModuleDef* D : Defs)
        {
            UModuleCardWidget* Card = CreateWidget<UModuleCardWidget>(this, CardClass);
            Card->Init(D, Progress->GetDone(D->GetPrimaryAssetId()));
            Card->OnSelected.AddUObject(this, &UMedXRHubWidget::HandleSelected);
            Card->OnStart.AddUObject(this, &UMedXRHubWidget::StartModule);
            CardBox->AddChild(Card);
        }
    }));
}

void UMedXRHubWidget::StartModule(UMedXRModuleDef* Def)
{
    GetGameInstance()->GetSubsystem<UMedXRSessionSubsystem>()->Begin(Def, Mode); // mode + module survive the level change
    APlayerCameraManager* Cam = GetOwningPlayerCameraManager();
    Cam->StartCameraFade(0.f, 1.f, 0.4f, FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("0e1418"))), false, true);
    FTimerHandle T;
    GetWorld()->GetTimerManager().SetTimer(T, FTimerDelegate::CreateWeakLambda(this, [this, Def]
    {
        UGameplayStatics::OpenLevelBySoftObjectPtr(this, Def->Level);
    }), 0.4f, false);
}
```

`UMedXRSessionSubsystem` (a `UGameInstanceSubsystem`) holds the current module, mode and step, and saves progress to a `USaveGame` on each step. That is what drives Resume and the progress bars.
