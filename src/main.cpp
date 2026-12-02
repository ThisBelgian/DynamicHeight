#include "DynamicHeight.h"
#include "Settings.h"

namespace
{
	void MessageHandler(F4SE::MessagingInterface::Message* a_msg)
	{
		switch (a_msg->type) {
		case F4SE::MessagingInterface::kGameDataReady:
			{
				Settings::Load();
				static bool taskAdded = false;
				if (!taskAdded) {
					F4SE::GetTaskInterface()->AddTaskPermanent([]() { DynamicHeight::OnFrame(); });
					taskAdded = true;
					REX::INFO("Dynamic Height running");
				}
			}
			break;
		case F4SE::MessagingInterface::kPreLoadGame:
			DynamicHeight::RequestReset();
			break;
		case F4SE::MessagingInterface::kPostLoadGame:
		case F4SE::MessagingInterface::kNewGame:
			Settings::Load();  // ini changes apply on the next save load
			DynamicHeight::RequestReset();
			break;
		default:
			break;
		}
	}
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* a_f4se)
{
	F4SE::Init(a_f4se);

	if (!F4SE::GetMessagingInterface()->RegisterListener(MessageHandler)) {
		REX::ERROR("Could not register message listener");
		return false;
	}

	REX::INFO("DynamicHeight loaded");
	return true;
}
