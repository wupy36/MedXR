#include "DesktopPlatformModule.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "IDesktopPlatform.h"
#include "IPythonScriptPlugin.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ToolMenus.h"

DEFINE_LOG_CATEGORY_STATIC(LogMedXREditor, Log, All);

#define LOCTEXT_NAMESPACE "MedXREditor"

/**
 * Editor glue for the patient-model pipeline.
 * Tools > MedXR > Import Anatomy Set...   (folder picker -> medxr_import.import_assembly)
 * Tools > MedXR > Bootstrap Project Assets (input, materials, maps)
 * Console: MedXR.ImportAssembly <src_dir> [dest=/Game/MedXR/Data/Anatomy] [asset_name]
 * The import logic lives in Content/Python so technical artists can change it without a C++ build.
 */
class FMedXREditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		ImportCommand = IConsoleManager::Get().RegisterConsoleCommand(
			TEXT("MedXR.ImportAssembly"),
			TEXT("MedXR.ImportAssembly <src_dir_with_manifest.json> [dest_path] [asset_name]"),
			FConsoleCommandWithArgsDelegate::CreateStatic(&FMedXREditorModule::ImportFromArgs));

		UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FMedXREditorModule::RegisterMenus));
	}

	virtual void ShutdownModule() override
	{
		if (ImportCommand)
		{
			IConsoleManager::Get().UnregisterConsoleObject(ImportCommand);
			ImportCommand = nullptr;
		}
		UToolMenus::UnRegisterStartupCallback(this);
		UToolMenus::UnregisterOwner(this);
	}

private:
	static FString PyQuote(const FString& S)
	{
		return TEXT("'") + S.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("'"), TEXT("\\'")) + TEXT("'");
	}

	static bool RunPython(const FString& Command)
	{
		IPythonScriptPlugin* Py = IPythonScriptPlugin::Get();
		if (!Py || !Py->IsPythonAvailable())
		{
			UE_LOG(LogMedXREditor, Error, TEXT("Python is not available. Enable the Python Editor Script Plugin."));
			return false;
		}
		UE_LOG(LogMedXREditor, Log, TEXT("py: %s"), *Command);
		return Py->ExecPythonCommand(*Command);
	}

	static void Import(const FString& SrcDir, const FString& Dest, const FString& AssetName)
	{
		RunPython(FString::Printf(TEXT("import importlib, medxr_import; importlib.reload(medxr_import); medxr_import.import_assembly(%s, %s, %s)"),
			*PyQuote(SrcDir), *PyQuote(Dest), *PyQuote(AssetName)));
	}

	static void ImportFromArgs(const TArray<FString>& Args)
	{
		if (Args.Num() < 1)
		{
			UE_LOG(LogMedXREditor, Warning, TEXT("Usage: MedXR.ImportAssembly <src_dir> [dest_path] [asset_name]"));
			return;
		}
		const FString Src = Args[0];
		const FString Dest = Args.Num() > 1 ? Args[1] : TEXT("/Game/MedXR/Data/Anatomy");
		FString Trimmed = Src;
		while (Trimmed.EndsWith(TEXT("/")) || Trimmed.EndsWith(TEXT("\\")))
		{
			Trimmed.LeftChopInline(1);
		}
		const FString Name = Args.Num() > 2 ? Args[2] : TEXT("DA_") + FPaths::GetCleanFilename(Trimmed);
		Import(Src, Dest, Name);
	}

	void RegisterMenus()
	{
		FToolMenuOwnerScoped OwnerScoped(this);
		UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools");
		FToolMenuSection& Section = Menu->AddSection("MedXR", LOCTEXT("MedXRSection", "MedXR"));

		Section.AddMenuEntry("MedXRImportAnatomy",
			LOCTEXT("ImportAnatomy", "Import Anatomy Set..."),
			LOCTEXT("ImportAnatomyTip", "Pick a folder produced by tools/prep_parts.py (contains manifest.json) and build an anatomy DataAsset from it."),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateLambda([]()
			{
				IDesktopPlatform* Desktop = FDesktopPlatformModule::Get();
				if (!Desktop)
				{
					return;
				}
				FString Folder;
				const void* Parent = FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr);
				if (Desktop->OpenDirectoryDialog(Parent, TEXT("Select prepared anatomy folder (with manifest.json)"), FPaths::ProjectDir(), Folder))
				{
					const FString Name = TEXT("DA_") + FPaths::GetCleanFilename(Folder);
					Import(Folder, TEXT("/Game/MedXR/Data/Anatomy"), Name);
				}
			})));

		Section.AddMenuEntry("MedXRBootstrap",
			LOCTEXT("Bootstrap", "Bootstrap Project Assets"),
			LOCTEXT("BootstrapTip", "Create input actions, materials, the clip-plane parameter collection, a sample scenario and the Hub/Anatomy/Ventilator maps. Safe to re-run."),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateLambda([]()
			{
				RunPython(TEXT("import importlib, medxr_bootstrap; importlib.reload(medxr_bootstrap); medxr_bootstrap.run()"));
			})));
	}

	IConsoleObject* ImportCommand = nullptr;
};

IMPLEMENT_MODULE(FMedXREditorModule, MedXREditor);

#undef LOCTEXT_NAMESPACE
