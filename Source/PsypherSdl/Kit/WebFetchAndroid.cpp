#include "Kit/WebFetch.h"

#include <SDL3/SDL_platform_defines.h>

#if defined(SDL_PLATFORM_ANDROID)
#include <SDL3/SDL_system.h>

#include <jni.h>

namespace SdlKit
{
	/** The program's activity asks: its fetchWebPage gives the status' two bytes and the page. */
	FWebPage FetchWebPage(const FWebQuery& Query, const std::atomic<bool>&)
	{
		JNIEnv* const Java = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
		const jobject Activity = static_cast<jobject>(SDL_GetAndroidActivity());
		if (Java == nullptr || Activity == nullptr)
		{
			return {};
		}
		FWebPage Page;
		if (Java->PushLocalFrame(16) == 0)
		{
			const jmethodID Fetch = Java->GetMethodID(Java->GetObjectClass(Activity), "fetchWebPage",
				"(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;II)[B");
			const jbyteArray Answer = Fetch != nullptr ? static_cast<jbyteArray>(Java->CallObjectMethod(Activity, Fetch, Java->NewStringUTF(Query.Address.c_str()),
				Java->NewStringUTF(Query.Agent.c_str()), Java->NewStringUTF(Query.Form.c_str()), Java->NewStringUTF(FormType), static_cast<jint>(AnswerSeconds),
				static_cast<jint>(MostPageBytes))) : nullptr;
			if (Java->ExceptionCheck())
			{
				Java->ExceptionClear();
			}
			else if (const jsize Size = Answer != nullptr ? Java->GetArrayLength(Answer) : 0; 2 <= Size)
			{
				std::string Bytes(static_cast<std::size_t>(Size), '\0');
				Java->GetByteArrayRegion(Answer, 0, Size, reinterpret_cast<jbyte*>(Bytes.data()));
				Page.Status = static_cast<unsigned char>(Bytes[0]) << 8 | static_cast<unsigned char>(Bytes[1]);
				Page.Body = Bytes.substr(2);
			}
			Java->PopLocalFrame(nullptr);
		}
		Java->DeleteLocalRef(Activity);
		return Page;
	}
}
#endif
