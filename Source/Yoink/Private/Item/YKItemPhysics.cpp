#include "Item/YKItemPhysics.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Item/Steal/YKStealDepositPoint.h"
#include "Item/YKBaseItem.h"
#include "Item/YKBaseWeapon.h"
#include "TimerManager.h"

namespace
{
	//물리를 끈 아이템을 붙일 바닥을 찾는 최대 거리임. 단위는 cm
	constexpr float SettleSnapTraceDepth = 3000.0f;

	//이보다 빠르게 내려가는 중이면 아직 떨어지는 것으로 봄. 단위는 cm/s임
	constexpr float FallingSpeed = 100.0f;

	//떨어진 아이템을 다시 확인하는 간격임. 단위는 초임
	constexpr float RestCheckInterval = 0.25f;
	constexpr float FloorProbeDepth = 20.0f;

	struct FItemPhysicsSession
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FTimerHandle CheckTimer;
		double LandingTime = -1.0;
		uint64 Serial = 0;
		bool bSnapToFloor = false;
	};

	TMap<TWeakObjectPtr<AYKBaseItem>, FItemPhysicsSession> Sessions;
	FDelegateHandle WorldCleanupHandle;
	uint64 NextSessionSerial = 0;

	bool HasValidRoot(const AYKBaseItem* Item)
	{
		return IsValid(Item) && Item->HasAuthority() && IsValid(Item->GetWorld()) && IsValid(Item->ItemMesh)
			&& Item->GetRootComponent() == Item->ItemMesh.Get() && !Item->GetAttachParentActor()
			&& Item->ItemMesh->Mobility == EComponentMobility::Movable;
	}

	bool CanContinueSimulation(const AYKBaseItem* Item)
	{
		//물리로 떨어지는 중인 아이템인지 확인함. 그사이 주웠거나 반납했으면 아님
		//반납 중에 물리가 남은 예외는 정리를 마칠 때까지 포함함
		return HasValidRoot(Item) && Item->ItemMesh->IsSimulatingPhysics()
			&& (Item->ItemState == EYKItemState::World || Item->ItemState == EYKItemState::Dropped
				|| Item->ItemState == EYKItemState::Deposited);
	}

	void ForgetSession(const TWeakObjectPtr<AYKBaseItem>& Key)
	{
		if (FItemPhysicsSession* Session = Sessions.Find(Key))
		{
			if (UWorld* World = Session->World.Get())
			{
				World->GetTimerManager().ClearTimer(Session->CheckTimer);
			}
			Sessions.Remove(Key);
		}
		if (Sessions.IsEmpty() && WorldCleanupHandle.IsValid())
		{
			FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
			WorldCleanupHandle.Reset();
		}
	}

	void HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
	{
		const TWeakObjectPtr<UWorld> WorldKey(World);
		TArray<TWeakObjectPtr<AYKBaseItem>> ExpiredItems;
		for (const auto& Pair : Sessions)
		{
			if (Pair.Value.World == WorldKey || !Pair.Value.World.IsValid())
			{
				ExpiredItems.Add(Pair.Key);
			}
		}
		for (const auto& Key : ExpiredItems)
		{
			ForgetSession(Key);
		}
	}

	FItemPhysicsSession& AddSession(AYKBaseItem* Item)
	{
		ForgetSession(Item);
		if (!WorldCleanupHandle.IsValid())
		{
			WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddStatic(&HandleWorldCleanup);
		}
		FItemPhysicsSession& Session = Sessions.Add(Item);
		Session.World = Item->GetWorld();
		Session.Mesh = Item->ItemMesh;
		Session.Serial = ++NextSessionSerial;
		Session.bSnapToFloor = Item->ItemState != EYKItemState::World;
		return Session;
	}

	bool HasFloorSupport(const AYKBaseItem* Item)
	{
		const FBoxSphereBounds Bounds = Item->ItemMesh->Bounds;
		const FVector Bottom = Bounds.Origin - FVector::UpVector * Bounds.BoxExtent.Z;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ItemPhysicsFloor), false, Item);
		FHitResult Hit;
		if (Item->GetWorld()->LineTraceSingleByObjectType(Hit, Bottom + FVector::UpVector * YKItemPhysics::DropFloorClearance,
			Bottom - FVector::UpVector * FloorProbeDepth, FCollisionObjectQueryParams(ECC_WorldStatic), Params)
			&& Hit.ImpactNormal.Z >= YKItemPhysics::FloorNormalMinZ
			&& Bottom.Z - Hit.ImpactPoint.Z <= YKItemPhysics::DropFloorClearance)
		{
			return true;
		}
		//렌더링 바닥과 실제 충돌 바닥이 다르면 충돌 형상으로 접촉을 확인함
		FComponentQueryParams ShapeParams(SCENE_QUERY_STAT(ItemPhysicsFloorShape), Item);
		TArray<FHitResult> Hits;
		Item->GetWorld()->ComponentSweepMulti(Hits, Item->ItemMesh, Item->GetActorLocation(),
			Item->GetActorLocation() - FVector::UpVector * FloorProbeDepth, Item->GetActorQuat(), ShapeParams);
		for (const FHitResult& ShapeHit : Hits)
		{
			const UPrimitiveComponent* Floor = ShapeHit.GetComponent();
			if (ShapeHit.bBlockingHit && Floor && Floor->GetCollisionObjectType() == ECC_WorldStatic
				&& ShapeHit.ImpactNormal.Z >= YKItemPhysics::FloorNormalMinZ
				&& ShapeHit.Time * FloorProbeDepth <= YKItemPhysics::DropFloorClearance)
			{
				return true;
			}
		}
		return false;
	}

	//떨어진 아이템의 물리를 끄고 그 자리에서 다시 주울 수 있게 함
	void StopItemPhysics(AYKBaseItem* Item)
	{
		const FItemPhysicsSession* Session = Sessions.Find(Item);
		const bool bSnapToFloor = Session && Session->bSnapToFloor;
		ForgetSession(Item);
		Item->ItemMesh->SetNotifyRigidBodyCollision(false);
		Item->ItemMesh->SetSimulatePhysics(false);

		if (bSnapToFloor)
		{
			//튀어 오른 순간이나 다른 물체 위에서 멈춰도 공중에 남지 않게 바로 아래 고정 바닥에 붙임
			const FBoxSphereBounds Bounds = Item->ItemMesh->Bounds;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ItemSettleSnap), false, Item);
			FHitResult Hit;
			if (Item->GetWorld()->LineTraceSingleByObjectType(Hit, Bounds.Origin, Bounds.Origin - FVector::UpVector * SettleSnapTraceDepth,
				FCollisionObjectQueryParams(ECC_WorldStatic), Params))
			{
				const float Gap = Hit.Distance - Bounds.BoxExtent.Z - YKItemPhysics::DropFloorClearance;
				if (Gap > 0.0f)
				{
					Item->AddActorWorldOffset(-FVector::UpVector * Gap, false, nullptr, ETeleportType::TeleportPhysics);
				}
			}
		}

		//바닥에 멈춘 무기는 일반 아이템처럼 캐릭터를 막음
		if (AYKBaseWeapon* Weapon = Cast<AYKBaseWeapon>(Item))
		{
			Weapon->RefreshPawnCollision();
		}
		Item->ForceNetUpdate();
		// 아이템을 내려놓은 직후 Overlap 정보를 갱신
		if (IsValid(Item->InteractionCollision))
		{
			Item->InteractionCollision->UpdateOverlaps();
		}

		// 현재 월드에 존재하는 DepositPoint 검사
		for (TActorIterator<AYKStealDepositPoint> It(Item->GetWorld()); It; ++It)
		{
			AYKStealDepositPoint* DepositPoint = *It;
			if (IsValid(DepositPoint))
			{
				DepositPoint->TryScoreItemIfOverlapping(Item);
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[ItemCarry][Server] Settled=%s Location=%s"), *Item->GetName(), *Item->GetActorLocation().ToCompactString());
	}

	void PollItem(const TWeakObjectPtr<AYKBaseItem>& Key, uint64 Serial);

	void ScheduleCheck(const TWeakObjectPtr<AYKBaseItem>& Key)
	{
		FItemPhysicsSession* Session = Sessions.Find(Key);
		UWorld* World = Session ? Session->World.Get() : nullptr;
		if (!World)
		{
			ForgetSession(Key);
			return;
		}
		float Delay = RestCheckInterval;
		if (Session->LandingTime >= 0.0)
		{
			const double Remaining = Session->LandingTime + YKItemPhysics::DroppedItemStopDelay - World->GetTimeSeconds();
			if (Remaining > UE_KINDA_SMALL_NUMBER)
			{
				Delay = FMath::Min(Delay, static_cast<float>(Remaining));
			}
		}
		const uint64 Serial = Session->Serial;
		//아이템이 삭제돼도 월드가 살아 있으면 남은 세션을 지우러 한 번 더 실행됨
		World->GetTimerManager().SetTimer(Session->CheckTimer, FTimerDelegate::CreateWeakLambda(World, [Key, Serial]()
		{
			PollItem(Key, Serial);
		}), Delay, false);
	}

	//낙하한 아이템만 검사하며, 떨어뜨린 캐릭터가 사라져도 아이템이 멈출 때까지 확인함
	void PollItem(const TWeakObjectPtr<AYKBaseItem>& Key, uint64 Serial)
	{
		FItemPhysicsSession* Session = Sessions.Find(Key);
		if (!Session || Session->Serial != Serial)
		{
			return;
		}
		AYKBaseItem* Item = Key.Get();
		//새로 주웠거나 다른 루트에 붙인 아이템은 이전 물리 정리에서 제외함
		if (!CanContinueSimulation(Item) || Session->World != Item->GetWorld() || Session->Mesh != Item->ItemMesh.Get())
		{
			ForgetSession(Key);
			return;
		}
		if (!Item->ItemMesh->IsAnyRigidBodyAwake())
		{
			StopItemPhysics(Item);
			return;
		}
		const float VerticalSpeed = Item->ItemMesh->GetPhysicsLinearVelocity().Z;
		const bool bSupported = HasFloorSupport(Item);
		if (Session->LandingTime < 0.0 && VerticalSpeed <= UE_KINDA_SMALL_NUMBER && bSupported)
		{
			YKItemPhysics::StopAfterLanding(Item);
			return;
		}
		//바닥에 닿고 기다린 뒤에 불림. 구르는 중이어도 물리를 끔
		if (Session->LandingTime >= 0.0 && Item->GetWorld()->GetTimeSeconds() >= Session->LandingTime + YKItemPhysics::DroppedItemStopDelay)
		{
			//턱에서 굴러떨어져 아직 내려가는 중이면 공중에서 멈추지 않게 조금 뒤에 다시 확인함
			if (VerticalSpeed >= -FallingSpeed && VerticalSpeed <= UE_KINDA_SMALL_NUMBER && bSupported)
			{
				StopItemPhysics(Item);
				return;
			}
		}
		//움직이고 있으면 물리를 유지하고 다시 확인함. 아이템이 삭제되면 예약도 끝남
		ScheduleCheck(Key);
	}
}

bool YKItemPhysics::StartSimulation(AYKBaseItem* Item)
{
	if (!HasValidRoot(Item) || Item->ItemMesh->IsSimulatingPhysics()
		|| (Item->ItemState != EYKItemState::World && Item->ItemState != EYKItemState::Dropped))
	{
		return false;
	}
	ForgetSession(Item);
	UStaticMeshComponent* Mesh = Item->ItemMesh;
	const ECollisionEnabled::Type PreviousCollision = Mesh->GetCollisionEnabled();
	const bool bPreviousGravity = Mesh->IsGravityEnabled();
	if (!Mesh->IsPhysicsCollisionEnabled())
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	Mesh->SetEnableGravity(true);
	Mesh->SetSimulatePhysics(true);
	if (!Mesh->IsSimulatingPhysics())
	{
		Mesh->SetEnableGravity(bPreviousGravity);
		Mesh->SetCollisionEnabled(PreviousCollision);
		return false;
	}
	AddSession(Item);
	if (AYKBaseWeapon* Weapon = Cast<AYKBaseWeapon>(Item))
	{
		Weapon->RefreshPawnCollision();
	}
	Item->ForceNetUpdate();
	return true;
}

void YKItemPhysics::CheckForRest(AYKBaseItem* Item)
{
	if (!CanContinueSimulation(Item))
	{
		ForgetSession(Item);
		return;
	}
	FItemPhysicsSession* Session = Sessions.Find(Item);
	if (!Session)
	{
		Session = &AddSession(Item);
	}
	PollItem(Item, Session->Serial);
}

void YKItemPhysics::StopAfterLanding(AYKBaseItem* Item)
{
	if (!CanContinueSimulation(Item))
	{
		ForgetSession(Item);
		return;
	}
	FItemPhysicsSession* Session = Sessions.Find(Item);
	if (!Session)
	{
		Session = &AddSession(Item);
	}
	//같은 착지에서 여러 번 부딪혀도 정지 시각을 뒤로 미루지 않음
	if (Session->LandingTime < 0.0)
	{
		Session->LandingTime = Item->GetWorld()->GetTimeSeconds();
		ScheduleCheck(Item);
	}
}

bool YKItemPhysics::ApplyImpulse(AYKBaseItem* Item, const FVector& VelocityChange)
{
	if (VelocityChange.ContainsNaN() || VelocityChange.IsNearlyZero() || !StartSimulation(Item))
	{
		return false;
	}
	//질량 대신 같은 속도 변화를 주므로 무게와 관계없이 비슷하게 밀려남
	Item->ItemMesh->AddImpulse(VelocityChange, NAME_None, true);
	Item->ItemMesh->WakeAllRigidBodies();
	Item->ForceNetUpdate();
	CheckForRest(Item);
	return true;
}
