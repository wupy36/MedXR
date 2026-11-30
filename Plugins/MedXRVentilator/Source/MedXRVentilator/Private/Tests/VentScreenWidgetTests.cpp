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
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Framework/Application/SlateApplication.h"
#include "Slate/WidgetRenderer.h"
#include "TextureResource.h"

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

// Renders the G5 screen with a ventilating controller to Saved/VentScreen/*.png: one image near end-inspiration (lung
// full) and one at end-expiration, plus a stiff, high-resistance lung and a disconnect. Needs a renderer: skipped
// under -nullrhi. Run it from the editor: Automation RunTests MedXR.Ventilator.Widgets.RenderG5Screen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVentRenderG5ScreenTest, "MedXR.Ventilator.Widgets.RenderG5Screen", VentWidgetTests::Flags)
bool FVentRenderG5ScreenTest::RunTest(const FString&)
{
	if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized())
	{
		AddInfo(TEXT("No renderer: skipped."));
		return true;
	}
	UWorld* World = VentWidgetTests::FindEditorWorld();
	if (!TestNotNull(TEXT("a world to own the widgets"), World))
	{
		return true;
	}

	UVentilatorController* C = NewObject<UVentilatorController>(GetTransientPackage());
	UVentScreenViewModel* VM = NewObject<UVentScreenViewModel>(GetTransientPackage());
	VM->SetController(C);
	UVentScreen* Screen = CreateWidget<UVentScreen>(World, UVentScreen::StaticClass());
	Screen->SetViewModel(VM);
	TSharedRef<SWidget> Slate = Screen->TakeWidget();

	const FVector2D Size(UVentScreen::WidthPx, UVentScreen::HeightPx);
	FWidgetRenderer Renderer(true, false);
	UTextureRenderTarget2D* Target = FWidgetRenderer::CreateTargetFor(Size, TF_Bilinear, true);
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("VentScreen");

	auto Run = [&](float Seconds)
	{
		const float Dt = 1.f / 100.f;
		for (int32 K = 0; K < FMath::CeilToInt(Seconds / Dt); ++K)
		{
			C->AdvanceSimulation(Dt);
		}
		VM->Poll(0.f);
	};
	// Runs until the cycle is at Phase (0 = breath start) of the current period.
	auto RunToPhase = [&](float Phase)
	{
		const float Period = C->GetSettings().Period_s();
		const float Now = C->GetLatestSample().T;
		const float Into = FMath::Fmod(Now, Period);
		Run(FMath::Fmod(Phase * Period - Into + 2.f * Period, Period) + 0.01f);
	};
	auto Shot = [&](const TCHAR* Name)
	{
		Slate->SlatePrepass(1.f);
		Renderer.DrawWidget(Target, Slate, Size, 0.f);
		FlushRenderingCommands();
		TArray<FColor> Pixels;
		FTextureRenderTargetResource* Res = Target->GameThread_GetRenderTargetResource();
		if (!TestTrue(TEXT("read pixels"), Res && Res->ReadPixels(Pixels)))
		{
			return;
		}
		for (FColor& P : Pixels)
		{
			P.A = 255;
		}
		const FString File = Dir / FString(Name) + TEXT(".png");
		TestTrue(*FString::Printf(TEXT("saved %s"), *File), FImageUtils::SaveImageByExtension(*File, FImageView(Pixels.GetData(), Target->SizeX, Target->SizeY)));
		AddInfo(FString::Printf(TEXT("wrote %s"), *File));
	};

	Shot(TEXT("0_off"));
	C->TogglePower();
	VM->Poll(0.f);
	Shot(TEXT("1_standby"));

	C->AdjustTidalVolume(420.f);
	C->AdjustPEEP(8.f);
	VM->Poll(0.f);
	Shot(TEXT("2_pending"));
	VM->Confirm();
	C->ToggleVentilation();
	Run(7.f);
	const float TiFraction = C->GetSettings().EffectiveInspTime_s() / C->GetSettings().Period_s();
	RunToPhase(TiFraction * 0.95f);
	Shot(TEXT("3_inspiration"));
	RunToPhase(0.97f);
	Shot(TEXT("4_expiration"));

	C->SetCompliance(20.f);
	C->SetResistance(25.f);
	Run(7.f);
	RunToPhase(TiFraction * 0.95f);
	Shot(TEXT("5_stiff_lung"));

	C->SetCircuitConnected(false);
	Run(10.f); // a couple of breaths, so the disconnect alarm is up
	Shot(TEXT("6_disconnect"));

	// G5 steps 2-3: windows, the adjust panel with a typed entry, Vent Status and loops, a breathing patient in SPONT.
	C->SetCircuitConnected(true);
	C->SetCompliance(50.f);
	C->SetResistance(10.f);
	Run(8.f);
	VM->ToggleWindow(EVentWindow::Controls);
	VM->SelectItem(VentItem::FromSetting(EVentSetting::Oxygen));
	VM->PressKey(6);
	VM->PressKey(0);
	VM->Poll(0.f);
	Shot(TEXT("7_controls_keypad"));
	VM->PressKey(VentKey::Enter);
	VM->ClearSelection();
	VM->ToggleWindow(EVentWindow::Alarms);
	VM->SelectItem(VentItem::FromLimit(EVentAlarmLimit::PressureHigh));
	VM->Poll(0.f);
	Shot(TEXT("8_alarm_limits"));
	VM->ClearSelection();
	VM->ToggleWindow(EVentWindow::Modes);
	VM->SelectMode(EVentMode::PSIMV);
	VM->Poll(0.f);
	Shot(TEXT("9_modes"));
	VM->Cancel();
	VM->CloseWindow();
	VM->ChooseLowerLeft(EVentLowerLeft::VentStatus);
	VM->ChooseLowerRight(EVentLowerRight::PVLoop);
	Run(10.f);
	RunToPhase(0.9f);
	Shot(TEXT("10_status_pvloop"));

	C->SetVentMode(EVentMode::SPONT);
	C->SetPatientEffort(18.f, 6.f);
	VM->ChooseLowerLeft(EVentLowerLeft::DynamicLung);
	VM->ChooseLowerRight(EVentLowerRight::FVLoop);
	Run(20.f);
	Shot(TEXT("11_spont_fvloop"));
	VM->ToggleWindow(EVentWindow::Events);
	VM->Poll(0.f);
	Shot(TEXT("12_events"));

	VM->DeinitializeViewModel();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
