#include "SimCore.h"

#include "Combatant/CombatWorldSubsystem.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogSimCore);

IMPLEMENT_MODULE(FDefaultModuleImpl, SimCore)

namespace
{
	/** Combat.GeometrySelfTest — runs the M0 validation suite in the active
	 *  world (roadmap: scripted geometry + event checks, PASS/FAIL to the log). */
	FAutoConsoleCommandWithWorld GCmdCombatGeometrySelfTest(
		TEXT("Combat.GeometrySelfTest"),
		TEXT("Runs the SimCore geometry + damage/kill event self test; logs PASS/FAIL per case."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) {
			if (UCombatWorldSubsystem* Subsystem = World ? World->GetSubsystem<UCombatWorldSubsystem>() : nullptr)
			{
				const int32 Failures = Subsystem->RunGeometrySelfTest();
				UE_LOG(LogSimCore, Display, TEXT("Combat.GeometrySelfTest result: %s (%d failures)"),
					Failures == 0 ? TEXT("CLEAN") : TEXT("FAILURES"), Failures);
			}
			else
			{
				UE_LOG(LogSimCore, Warning, TEXT("Combat.GeometrySelfTest: no gameplay world."));
			}
		}));
}
