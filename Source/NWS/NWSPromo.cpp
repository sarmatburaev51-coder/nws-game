#include "NWSPromo.h"

#include "Dom/JsonObject.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	const FString WalletFileName(TEXT("promo_wallet.json"));
	const FString CatalogFileName(TEXT("promo_catalog.json"));

	FString LocalAppDataDir()
	{
		return FPaths::ConvertRelativePathToFull(FString(FPlatformProcess::UserSettingsDir()));
	}

	TArray<FNWSPromoDefinition> BuiltInCodes()
	{
		TArray<FNWSPromoDefinition> Codes;

		FNWSPromoDefinition First;
		First.Code = TEXT("NWS2026");
		First.Title = TEXT("Первый сон");
		First.Description = TEXT("Стартовый промокод NWS.");
		First.Points = 100;
		First.bActive = true;
		Codes.Add(First);

		FNWSPromoDefinition Second;
		Second.Code = TEXT("DREAMS");
		Second.Title = TEXT("Сновидец");
		Second.Description = TEXT("Бонус за интерес к истории.");
		Second.Points = 50;
		Second.bActive = true;
		Codes.Add(Second);

		FNWSPromoDefinition Secret;
		Secret.Code = TEXT("WONDERFULL");
		Secret.Title = TEXT("WONDERFULL");
		Secret.Description = TEXT("Секретный промокод-пасхалка. Ничего не даёт.");
		Secret.Points = 0;
		Secret.bActive = true;
		Secret.SuccessMessage = TEXT("успешно выдано!");
		Codes.Add(Secret);

		return Codes;
	}

	bool ParseCatalog(const FString& Json, TArray<FNWSPromoDefinition>& OutCodes)
	{
		TSharedPtr<FJsonObject> Root;
		TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			return false;
		}
		const TArray<TSharedPtr<FJsonValue>>* CodeValues = nullptr;
		if (!Root->TryGetArrayField(TEXT("codes"), CodeValues) || !CodeValues)
		{
			return false;
		}

		TArray<FNWSPromoDefinition> Parsed;
		for (const TSharedPtr<FJsonValue>& Value : *CodeValues)
		{
			const TSharedPtr<FJsonObject>* ObjectPtr = nullptr;
			if (!Value.IsValid() || !Value->TryGetObject(ObjectPtr) || !ObjectPtr || !ObjectPtr->IsValid())
			{
				continue;
			}
			const TSharedPtr<FJsonObject>& Object = *ObjectPtr;
			FNWSPromoDefinition Definition;
			if (!Object->TryGetStringField(TEXT("code"), Definition.Code) || Definition.Code.TrimStartAndEnd().IsEmpty())
			{
				continue;
			}
			Object->TryGetStringField(TEXT("title"), Definition.Title);
			Object->TryGetStringField(TEXT("description"), Definition.Description);
			Object->TryGetStringField(TEXT("successMessage"), Definition.SuccessMessage);
			Object->TryGetNumberField(TEXT("points"), Definition.Points);
			Definition.Points = FMath::Max(0, Definition.Points);
			if (!Object->TryGetBoolField(TEXT("active"), Definition.bActive))
			{
				Definition.bActive = true;
			}

			FString StartsAtText;
			if (Object->TryGetStringField(TEXT("startsAt"), StartsAtText) && !StartsAtText.IsEmpty())
			{
				FDateTime ParsedDate;
				if (FDateTime::ParseIso8601(*StartsAtText, ParsedDate))
				{
					Definition.bHasStartsAt = true;
					Definition.StartsAt = ParsedDate;
				}
			}
			FString ExpiresAtText;
			if (Object->TryGetStringField(TEXT("expiresAt"), ExpiresAtText) && !ExpiresAtText.IsEmpty())
			{
				FDateTime ParsedDate;
				if (FDateTime::ParseIso8601(*ExpiresAtText, ParsedDate))
				{
					Definition.bHasExpiresAt = true;
					Definition.ExpiresAt = ParsedDate;
				}
			}
			Parsed.Add(Definition);
		}

		if (Parsed.Num() == 0)
		{
			return false;
		}
		OutCodes = MoveTemp(Parsed);
		return true;
	}
}

FString NWSPromo::GetDirectory()
{
	return FPaths::Combine(LocalAppDataDir(), TEXT("NWSLauncher"));
}

FString NWSPromo::GetCatalogPath()
{
	return FPaths::Combine(GetDirectory(), CatalogFileName);
}

FString NWSPromo::GetWalletPath()
{
	return FPaths::Combine(GetDirectory(), WalletFileName);
}

FString NWSPromo::NormalizeCode(const FString& RawCode)
{
	FString Clean;
	Clean.Reserve(RawCode.Len());
	for (const TCHAR Ch : RawCode)
	{
		if (FChar::IsAlnum(Ch))
		{
			Clean.AppendChar(Ch);
		}
	}
	return Clean.ToUpper();
}

FNWSPromoWallet NWSPromo::LoadWallet()
{
	FNWSPromoWallet Wallet;
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *GetWalletPath()))
	{
		return Wallet;
	}
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return Wallet;
	}

	Root->TryGetNumberField(TEXT("points"), Wallet.Points);
	Wallet.Points = FMath::Max(0, Wallet.Points);
	const TArray<TSharedPtr<FJsonValue>>* RedeemedValues = nullptr;
	if (Root->TryGetArrayField(TEXT("redeemed"), RedeemedValues) && RedeemedValues)
	{
		for (const TSharedPtr<FJsonValue>& Value : *RedeemedValues)
		{
			const TSharedPtr<FJsonObject>* ObjectPtr = nullptr;
			if (!Value.IsValid() || !Value->TryGetObject(ObjectPtr) || !ObjectPtr || !ObjectPtr->IsValid())
			{
				continue;
			}
			const TSharedPtr<FJsonObject>& Object = *ObjectPtr;
			FNWSPromoRedemption Entry;
			if (!Object->TryGetStringField(TEXT("code"), Entry.Code) || Entry.Code.IsEmpty())
			{
				continue;
			}
			Object->TryGetStringField(TEXT("title"), Entry.Title);
			Object->TryGetNumberField(TEXT("points"), Entry.Points);
			Object->TryGetStringField(TEXT("redeemedAt"), Entry.RedeemedAtUtc);
			Wallet.Redeemed.Add(MoveTemp(Entry));
		}
	}
	return Wallet;
}

bool NWSPromo::SaveWallet(const FNWSPromoWallet& Wallet)
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("version"), 1);
	Root->SetNumberField(TEXT("points"), FMath::Max(0, Wallet.Points));
	TArray<TSharedPtr<FJsonValue>> RedeemedValues;
	for (const FNWSPromoRedemption& Entry : Wallet.Redeemed)
	{
		TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
		Object->SetStringField(TEXT("code"), Entry.Code);
		Object->SetStringField(TEXT("title"), Entry.Title);
		Object->SetNumberField(TEXT("points"), Entry.Points);
		Object->SetStringField(TEXT("redeemedAt"), Entry.RedeemedAtUtc);
		RedeemedValues.Add(MakeShared<FJsonValueObject>(Object));
	}
	Root->SetArrayField(TEXT("redeemed"), RedeemedValues);

	FString Json;
	TSharedRef<TJsonWriter<TCHAR>> Writer = TJsonWriterFactory<TCHAR>::Create(&Json);
	if (!FJsonSerializer::Serialize(Root, Writer))
	{
		return false;
	}

	const FString Path = GetWalletPath();
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	return FFileHelper::SaveStringToFile(Json, *Path);
}

bool NWSPromo::LoadCatalog(TArray<FNWSPromoDefinition>& OutCodes)
{
	FString Json;
	if (FFileHelper::LoadFileToString(Json, *GetCatalogPath()) && ParseCatalog(Json, OutCodes))
	{
		return true;
	}
	OutCodes = BuiltInCodes();
	return true;
}

bool NWSPromo::Redeem(const FString& RawCode, FString& OutMessage, int32& OutPoints, int32& OutRedeemedCount)
{
	const FString Normalized = NormalizeCode(RawCode);
	if (Normalized.IsEmpty())
	{
		OutMessage = TEXT("Введите промокод.");
		return false;
	}

	TArray<FNWSPromoDefinition> Definitions;
	LoadCatalog(Definitions);
	const FNWSPromoDefinition* Definition = Definitions.FindByPredicate(
		[&Normalized](const FNWSPromoDefinition& Item) { return NormalizeCode(Item.Code) == Normalized; });
	if (!Definition)
	{
		OutMessage = TEXT("Промокод не найден. Проверьте написание.");
		return false;
	}
	if (!Definition->bActive)
	{
		OutMessage = TEXT("Этот промокод сейчас отключён.");
		return false;
	}

	const FDateTime Now = FDateTime::UtcNow();
	if (Definition->bHasStartsAt && Now < Definition->StartsAt)
	{
		OutMessage = TEXT("Промокод ещё не активен.");
		return false;
	}
	if (Definition->bHasExpiresAt && Now > Definition->ExpiresAt)
	{
		OutMessage = TEXT("Срок действия промокода истёк.");
		return false;
	}

	FNWSPromoWallet Wallet = LoadWallet();
	if (Wallet.Redeemed.ContainsByPredicate([&Normalized](const FNWSPromoRedemption& Item)
		{
			return NormalizeCode(Item.Code) == Normalized;
		}))
	{
		OutMessage = TEXT("Этот промокод уже активирован на этом компьютере.");
		return false;
	}

	FNWSPromoRedemption Entry;
	Entry.Code = Definition->Code.TrimStartAndEnd().ToUpper();
	Entry.Title = Definition->Title.IsEmpty() ? Entry.Code : Definition->Title;
	Entry.Points = Definition->Points;
	const FDateTime NowUtc = FDateTime::UtcNow();
	Entry.RedeemedAtUtc = FString::Printf(TEXT("%04d-%02d-%02dT%02d:%02d:%02dZ"),
		NowUtc.GetYear(), NowUtc.GetMonth(), NowUtc.GetDay(), NowUtc.GetHour(), NowUtc.GetMinute(), NowUtc.GetSecond());
	const FString DisplayTitle = Entry.Title;
	Wallet.Redeemed.Add(MoveTemp(Entry));
	Wallet.Points += Definition->Points;
	if (!SaveWallet(Wallet))
	{
		OutMessage = TEXT("Не удалось сохранить активацию. Проверьте доступ к папке данных.");
		return false;
	}

	OutPoints = Wallet.Points;
	OutRedeemedCount = Wallet.Redeemed.Num();
	OutMessage = Definition->SuccessMessage.IsEmpty()
		? FString::Printf(TEXT("Промокод «%s» активирован: +%d баллов."), *DisplayTitle, Definition->Points)
		: Definition->SuccessMessage;
	return true;
}
