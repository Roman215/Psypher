#include "Kit/AndroidActivity.h"

#if defined(SDL_PLATFORM_ANDROID)
#include <SDL3/SDL_system.h>

#include <jni.h>

namespace SdlKit
{
	namespace
	{
		template <typename TCall>
		void OnActivity(const char* Method, const char* Signature, const TCall& Call)
		{
			JNIEnv* const Java = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
			const jobject Activity = static_cast<jobject>(SDL_GetAndroidActivity());
			if (Java == nullptr || Activity == nullptr)
			{
				return;
			}
			if (Java->PushLocalFrame(8) == 0)
			{
				if (const jmethodID Found = Java->GetMethodID(Java->GetObjectClass(Activity), Method, Signature); Found != nullptr)
				{
					Call(Java, Activity, Found);
				}
				if (Java->ExceptionCheck())
				{
					Java->ExceptionClear();
				}
				Java->PopLocalFrame(nullptr);
			}
			Java->DeleteLocalRef(Activity);
		}
	}

	void TellActivity(const char* Method)
	{
		OnActivity(Method, "()V", [](JNIEnv* Java, jobject Activity, jmethodID Found) { Java->CallVoidMethod(Activity, Found); });
	}

	void TellActivity(const char* Method, int Number)
	{
		OnActivity(Method, "(I)V", [Number](JNIEnv* Java, jobject Activity, jmethodID Found)
		{
			Java->CallVoidMethod(Activity, Found, static_cast<jint>(Number));
		});
	}

	std::string AskActivity(const char* Method, const std::string& Text)
	{
		std::string Said;
		OnActivity(Method, "(Ljava/lang/String;)Ljava/lang/String;", [&](JNIEnv* Java, jobject Activity, jmethodID Found)
		{
			const jstring Answer = static_cast<jstring>(Java->CallObjectMethod(Activity, Found, Java->NewStringUTF(Text.c_str())));
			if (Java->ExceptionCheck() || Answer == nullptr)
			{
				return;
			}
			if (const char* const Characters = Java->GetStringUTFChars(Answer, nullptr); Characters != nullptr)
			{
				Said = Characters;
				Java->ReleaseStringUTFChars(Answer, Characters);
			}
		});
		return Said;
	}
}
#endif
