#include "MedXRStationPortal.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Interaction/MedXRPokeButtonComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AMedXRStationPortal::AMedXRStationPortal()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Pedestal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pedestal"));
	Pedestal->SetupAttachment(Root);
	Pedestal->SetStaticMesh(Cube.Object);
	Pedestal->SetRelativeLocation(FVector(0, 0, 50));
	Pedestal->SetRelativeScale3D(FVector(0.3, 0.6, 1.0));
	Pedestal->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Button faces +X (towards the user), sitting on the angled top of the pedestal.
	Button = CreateDefaultSubobject<UMedXRPokeButtonComponent>(TEXT("Button"));
	Button->SetupAttachment(Root);
	Button->SetStaticMesh(Cylinder.Object);
	Button->SetRelativeLocation(FVector(16, 0, 105));
	Button->SetRelativeRotation(FRotator(-90, 0, 0)); // cylinder Z axis -> +X
	Button->SetRelativeScale3D(FVector(0.12, 0.12, 0.03));

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocation(FVector(16, 0, 125));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(6.f);
}

void AMedXRStationPortal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Label->SetText(DisplayName);
}

void AMedXRStationPortal::BeginPlay()
{
	Super::BeginPlay();
	Button->OnPressed.AddDynamic(this, &AMedXRStationPortal::HandlePressed);
}

void AMedXRStationPortal::HandlePressed(UMedXRPokeButtonComponent* /*Pressed*/)
{
	if (!StationLevel.IsNull())
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, StationLevel);
	}
}
