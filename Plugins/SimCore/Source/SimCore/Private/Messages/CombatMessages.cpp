#include "Messages/CombatMessages.h"

#include "GameFramework/GameplayMessageSubsystem.h"
#include "NativeGameplayTags.h"

// Native gameplay tags: channels the whole combat stack broadcasts on. The
// tree is Combat.<Domain>.<Event>; PartialMatch listeners can catch a domain.
UE_DEFINE_GAMEPLAY_TAG(TAG_Combat_Radar_Ping, TEXT("Combat.Radar.Ping"));
UE_DEFINE_GAMEPLAY_TAG(TAG_Combat_Radar_Lock, TEXT("Combat.Radar.Lock"));
UE_DEFINE_GAMEPLAY_TAG(TAG_Combat_Radar_Unlock, TEXT("Combat.Radar.Unlock"));
UE_DEFINE_GAMEPLAY_TAG(TAG_Combat_Missile_Launch, TEXT("Combat.Missile.Launch"));
UE_DEFINE_GAMEPLAY_TAG(TAG_Combat_Missile_Ended, TEXT("Combat.Missile.Ended"));
UE_DEFINE_GAMEPLAY_TAG(TAG_Combat_Gun_Fire, TEXT("Combat.Gun.Fire"));
UE_DEFINE_GAMEPLAY_TAG(TAG_Combat_Damage, TEXT("Combat.Damage"));
UE_DEFINE_GAMEPLAY_TAG(TAG_Combat_Kill, TEXT("Combat.Kill"));

namespace CombatTags
{
	const FGameplayTag RadarPing = TAG_Combat_Radar_Ping;
	const FGameplayTag RadarLock = TAG_Combat_Radar_Lock;
	const FGameplayTag RadarUnlock = TAG_Combat_Radar_Unlock;
	const FGameplayTag MissileLaunch = TAG_Combat_Missile_Launch;
	const FGameplayTag MissileEnded = TAG_Combat_Missile_Ended;
	const FGameplayTag GunFired = TAG_Combat_Gun_Fire;
	const FGameplayTag Damage = TAG_Combat_Damage;
	const FGameplayTag Kill = TAG_Combat_Kill;
}

namespace
{
	/** Router only exists in gameplay worlds; guard so tests and editor-world
	 *  callers fail soft. Returns nullptr when there is nowhere to broadcast. */
	UGameplayMessageSubsystem* GetRouter(const UObject* WorldContext)
	{
		if (!WorldContext || !UGameplayMessageSubsystem::HasInstance(WorldContext))
		{
			return nullptr;
		}
		return &UGameplayMessageSubsystem::Get(WorldContext);
	}
} // namespace

namespace CombatEvents
{
	void BroadcastRadarPing(const UObject* WorldContext, const FCombatRadarPingMessage& Message)
	{
		if (UGameplayMessageSubsystem* Router = GetRouter(WorldContext))
		{
			Router->BroadcastMessage(CombatTags::RadarPing, Message);
		}
	}

	void BroadcastRadarLock(const UObject* WorldContext, const FCombatRadarLockMessage& Message)
	{
		if (!GetRouter(WorldContext))
		{
			return;
		}
		UGameplayMessageSubsystem& Router = UGameplayMessageSubsystem::Get(WorldContext);
		Router.BroadcastMessage(Message.bLocked ? CombatTags::RadarLock : CombatTags::RadarUnlock, Message);
	}

	void BroadcastMissileLaunch(const UObject* WorldContext, const FCombatMissileLaunchMessage& Message)
	{
		if (UGameplayMessageSubsystem* Router = GetRouter(WorldContext))
		{
			Router->BroadcastMessage(CombatTags::MissileLaunch, Message);
		}
	}

	void BroadcastMissileEnded(const UObject* WorldContext, const FCombatMissileEndMessage& Message)
	{
		if (UGameplayMessageSubsystem* Router = GetRouter(WorldContext))
		{
			Router->BroadcastMessage(CombatTags::MissileEnded, Message);
		}
	}

	void BroadcastGunFired(const UObject* WorldContext, const FCombatWeaponFireMessage& Message)
	{
		if (UGameplayMessageSubsystem* Router = GetRouter(WorldContext))
		{
			Router->BroadcastMessage(CombatTags::GunFired, Message);
		}
	}

	void BroadcastDamage(const UObject* WorldContext, const FCombatDamageMessage& Message)
	{
		if (UGameplayMessageSubsystem* Router = GetRouter(WorldContext))
		{
			Router->BroadcastMessage(CombatTags::Damage, Message);
		}
	}

	void BroadcastKill(const UObject* WorldContext, const FCombatKillMessage& Message)
	{
		if (UGameplayMessageSubsystem* Router = GetRouter(WorldContext))
		{
			Router->BroadcastMessage(CombatTags::Kill, Message);
		}
	}
}
