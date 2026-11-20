#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "CommonTextBlock.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Misc/AutomationTest.h"
#include "Style/MedXRStyle.h"
#include "Style/MedXRTextStyles.h"
#include "UI/VentScreen.h"
#include "UI/VentScreenViewModel.h"
#include "UI/VentGuideViewModel.h"
#include "VentilatorActor.h"
#include "VentilatorController.h"
#include "Widgets/SWidget.h"
#include "World/MedXRPanelComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace VentWidgetTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** True if Slate can resolve this font info to a real font face for the given typeface. */
	bool DescribeFont(FAutomationTestBase& Test, const FString& What, const FSlateFontInfo& Info)
	{
		const FCompositeFont* Composite = Info.GetCompositeFont();
		const FString ObjectName = Info.FontObject ? Info.FontObject->GetPathName() : TEXT("<null>");
		if (!Composite)
		{
			Test.AddError(FString::Printf(TEXT("%s: no composite font (FontObject %s)"), *What, *ObjectName));
			return false;
		}
		bool bTypefaceFound = Info.TypefaceFontName.IsNone();
		bool bAllFacesValid = Composite->DefaultTypeface.Fonts.Num() > 0;
		FString Faces;
		for (const FTypefaceEntry& E : Composite->DefaultTypeface.Fonts)
		{
			const UObject* Face = E.Font.GetFontFaceAsset();
			Faces += FString::Printf(TEXT(" [%s -> %s]"), *E.Name.ToString(), Face ? *Face->GetPathName() : TEXT("<null face>"));
			bTypefaceFound |= E.Name == Info.TypefaceFontName;
			bAllFacesValid &= Face != nullptr || !E.Font.GetFontFilename().IsEmpty();
		}
		Test.AddInfo(FString::Printf(TEXT("%s: object %s, typeface '%s', size %.1f, faces:%s"),
			*What, *ObjectName, *Info.TypefaceFontName.ToString(), Info.Size, *Faces));
		if (!bTypefaceFound)
		{
			Test.AddWarning(FString::Printf(TEXT("%s: typeface '%s' not in the composite (Slate falls back to the first face)"), *What, *Info.TypefaceFontName.ToString()));
		}
		if (!bAllFacesValid)
		{
			Test.AddError(FString::Printf(TEXT("%s: composite has a typeface entry with no font face"), *What));
		}
		return bAllFacesValid;
	}

	UWorld* FindEditorWorld()
	{
		if (GEngine)
		{
			for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
			{
				if (Ctx.World() && (Ctx.WorldType == EWorldType::Editor || Ctx.WorldType == EWorldType::Game))
				{
					return Ctx.World();
				}
			}
		}
		return nullptr;
	}

	/** Every UCommonTextBlock under Root: report its font and text. */
	void DescribeTexts(FAutomationTestBase& Test, UUserWidget* Root)
	{
		if (!Root || !Root->WidgetTree)
		{
			return;
		}
		Root->WidgetTree->ForEachWidgetAndDescendants([&](UWidget* W)
		{
			if (const UTextBlock* T = Cast<UTextBlock>(W))
			{
				DescribeFont(Test, FString::Printf(TEXT("%s.%s \"%s\""), *Root->GetName(), *T->GetName(), *T->GetText().ToString()), T->GetFont());
			}
		});
	}
}

// Every MedXR type style resolves to a real font, both freshly built and as the CommonUI style CDO actually used.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentFontsResolveTest, "MedXR.Ventilator.Widgets.TypeStylesHaveFonts", VentWidgetTests::Flags)
bool FVentFontsResolveTest::RunTest(const FString&)
{
	const UEnum* Enum = StaticEnum<EMedXRTypeStyle>();
	for (int32 I = 0; I < Enum->NumEnums() - 1; ++I)
	{
		const EMedXRTypeStyle Style = static_cast<EMedXRTypeStyle>(Enum->GetValueByIndex(I));
		const FString Name = Enum->GetNameStringByIndex(I);
		VentWidgetTests::DescribeFont(*this, Name + TEXT(" (MedXRStyle::Font now)"), MedXRStyle::Font(Style));
		if (const UCommonTextStyle* CDO = MedXRStyle::TextStyleClass(Style).GetDefaultObject())
		{
			FSlateFontInfo Info;
			CDO->GetFont(Info);
			VentWidgetTests::DescribeFont(*this, Name + TEXT(" (style CDO)"), Info);
		}
	}
	return true;
}

// The two vent panels with no viewmodel (the editor-world state) build, lay out and prepass.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentPanelsNoViewModelTest, "MedXR.Ventilator.Widgets.PanelsPrepassWithoutViewModel", VentWidgetTests::Flags)
bool FVentPanelsNoViewModelTest::RunTest(const FString&)
{
	UWorld* World = VentWidgetTests::FindEditorWorld();
	if (!TestNotNull(TEXT("a world to own the widgets"), World))
	{
		return true;
	}
	for (TSubclassOf<UUserWidget> Class : { TSubclassOf<UUserWidget>(UVentScreen::StaticClass()), TSubclassOf<UUserWidget>(UVentGuidePanel::StaticClass()) })
	{
		UUserWidget* W = CreateWidget<UUserWidget>(World, Class);
		if (!TestNotNull(*FString::Printf(TEXT("%s created"), *Class->GetName()), W))
		{
			continue;
		}
		TSharedRef<SWidget> Slate = W->TakeWidget();
		Slate->SlatePrepass(1.f);
		AddInfo(FString::Printf(TEXT("%s desired size %s"), *Class->GetName(), *Slate->GetDesiredSize().ToString()));
		VentWidgetTests::DescribeTexts(*this, W);
	}
	return true;
}

// Same, with a live viewmodel (the PIE / game state).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentPanelsWithViewModelTest, "MedXR.Ventilator.Widgets.PanelsPrepassWithViewModel", VentWidgetTests::Flags)
bool FVentPanelsWithViewModelTest::RunTest(const FString&)
{
	UWorld* World = VentWidgetTests::FindEditorWorld();
	if (!TestNotNull(TEXT("a world to own the widgets"), World))
	{
		return true;
	}
	UVentilatorController* C = NewObject<UVentilatorController>(GetTransientPackage());
	UVentScreenViewModel* VM = NewObject<UVentScreenViewModel>(GetTransientPackage());
	VM->SetController(C);
	C->TogglePower();
	C->AdjustPEEP(8.f);

	UVentScreen* Screen = CreateWidget<UVentScreen>(World, UVentScreen::StaticClass());
	Screen->SetViewModel(VM);
	TSharedRef<SWidget> Slate = Screen->TakeWidget();
	Slate->SlatePrepass(1.f);
	AddInfo(FString::Printf(TEXT("VentScreen with VM desired size %s"), *Slate->GetDesiredSize().ToString()));
	VentWidgetTests::DescribeTexts(*this, Screen);
	VM->DeinitializeViewModel();
	return true;
}

// The actor as the editor creates it: its two panel components register in an editor world and build their widgets.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentActorEditorWorldTest, "MedXR.Ventilator.Widgets.ActorInEditorWorld", VentWidgetTests::Flags)
bool FVentActorEditorWorldTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Editor, false, TEXT("VentWidgetTestWorld"));
	if (!TestNotNull(TEXT("temp world"), World))
	{
		return true;
	}
	FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Editor);
	Ctx.SetCurrentWorld(World);

	AVentilatorActor* Actor = World->SpawnActor<AVentilatorActor>();
	TestNotNull(TEXT("actor spawned"), Actor);
	if (Actor)
	{
		TArray<UMedXRPanelComponent*> Panels;
		Actor->GetComponents(Panels);
		TestEqual(TEXT("two panels"), Panels.Num(), 2);
		for (UMedXRPanelComponent* P : Panels)
		{
			P->InitWidget();
			UUserWidget* W = P->GetUserWidgetObject();
			AddInfo(FString::Printf(TEXT("%s widget %s"), *P->GetName(), W ? *W->GetClass()->GetName() : TEXT("<none>")));
			if (W)
			{
				TSharedRef<SWidget> Slate = W->TakeWidget();
				Slate->SlatePrepass(1.f);
				VentWidgetTests::DescribeTexts(*this, W);
			}
		}
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
