#include "NWSProfileSave.h"

UNWSProfileSave::UNWSProfileSave()
	: Nickname(GetDefaultNickname())
	, NicknameColor(FLinearColor(0.95f, 0.04f, 0.03f, 1.0f))
	, bGameJoltVerified(false)
	, SelectedSurvivor(TEXT("Alina"))
	, SelectedRole(TEXT("Survivor"))
	, SelectedKiller(TEXT("Sarmat"))
{
}
