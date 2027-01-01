#include "Play/EngineWebPages.h"

#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/ConfigCacheIni.h"
#include "PsypherLog.h"

namespace
{
	constexpr float AnswerSeconds = 15.0f;
}

FString ProjectVersion()
{
	FString Version;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
	return Version;
}

FEngineWebPages::~FEngineWebPages()
{
	for (const TPair<uint32, FAsked>& Question : Questions)
	{
		Question.Value.Request->OnProcessRequestComplete().Unbind();
		Question.Value.Request->CancelRequest();
	}
}

uint32 FEngineWebPages::Ask(const Psypher::FWebQuery& Query)
{
	const FHttpRequestRef Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(UTF8_TO_TCHAR(Query.Address.c_str()));
	// The engine's own agent names the computer's system.
	Request->SetHeader(TEXT("User-Agent"), Query.Agent.empty() ? TEXT("Psypher/") + ProjectVersion() : FString(UTF8_TO_TCHAR(Query.Agent.c_str())));
	Request->SetTimeout(AnswerSeconds);
	Request->SetVerb(Query.Form.empty() ? TEXT("GET") : TEXT("POST"));
	if (!Query.Form.empty())
	{
		Request->SetHeader(TEXT("Content-Type"), TEXT("application/x-www-form-urlencoded"));
		Request->SetContent(TArray<uint8>(reinterpret_cast<const uint8*>(Query.Form.data()), static_cast<int32>(Query.Form.size())));
	}
	const uint32 Number = ++LastNumber;
	Request->OnProcessRequestComplete().BindLambda([this, Number](FHttpRequestPtr, FHttpResponsePtr Response, bool bAnswered)
	{
		if (FAsked* const Asked = Questions.Find(Number))
		{
			Psypher::FWebAnswer& Answer = Asked->Answer.emplace();
			if (bAnswered && Response.IsValid())
			{
				const TArray<uint8>& Content = Response->GetContent();
				Answer.Status = Response->GetResponseCode();
				Answer.Body.assign(reinterpret_cast<const char*>(Content.GetData()), static_cast<std::size_t>(Content.Num()));
			}
		}
	});
	Questions.Add(Number, {Request, std::nullopt});
	if (!Request->ProcessRequest())
	{
		Request->OnProcessRequestComplete().Unbind();
		Questions.Remove(Number);
		return 0;
	}
	return Number;
}

std::optional<Psypher::FWebAnswer> FEngineWebPages::TakeAnswer(uint32 Number)
{
	FAsked* const Asked = Questions.Find(Number);
	if (Asked == nullptr || !Asked->Answer)
	{
		return std::nullopt;
	}
	std::optional<Psypher::FWebAnswer> Taken = std::move(Asked->Answer);
	Questions.Remove(Number);
	return Taken;
}

bool FEngineWebPages::Open(const std::string& Address)
{
	FString Error;
	FPlatformProcess::LaunchURL(UTF8_TO_TCHAR(Address.c_str()), nullptr, &Error);
	if (!Error.IsEmpty())
	{
		UE_LOG(LogPsypher, Warning, TEXT("No browser opened %hs: %s"), Address.c_str(), *Error);
	}
	return Error.IsEmpty();
}
