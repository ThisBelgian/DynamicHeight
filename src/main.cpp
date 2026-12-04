#include "DynamicHeight.h"
#include "Settings.h"

namespace
{
	// ---- running DynamicHeight::OnFrame once per frame ----
	//
	// NG / AE: F4SE's permanent task (F4SE 0.7.x+).
	// OG:      F4SE 0.6.23 has no permanent task, and re-adding a task from inside
	//          a running task would loop forever. So the two OG queues take turns:
	//          the main task runs the frame and schedules a UI task, and the UI task
	//          schedules the next main task. Each queue is processed once per frame.

	void ScheduleOGFrame();

	void RunOGFrame()
	{
		DynamicHeight::OnFrame();
		F4SE::GetTaskInterface()->AddUITask([]() { ScheduleOGFrame(); });
	}

	void ScheduleOGFrame()
	{
		F4SE::GetTaskInterface()->AddTask([]() { RunOGFrame(); });
	}

	void StartFrameLoop()
	{
		static bool started = false;
		if (started) {
			return;
		}
		started = true;

		if (REX::FModule::IsRuntimeOG()) {
			ScheduleOGFrame();
			REX::INFO("Dynamic Height running (OG 1.10.163)");
		} else {
			F4SE::GetTaskInterface()->AddTaskPermanent([]() { DynamicHeight::OnFrame(); });
			REX::INFO("Dynamic Height running (NG/AE)");
		}
	}

	void MessageHandler(F4SE::MessagingInterface::Message* a_msg)
	{
		switch (a_msg->type) {
		case F4SE::MessagingInterface::kGameDataReady:
			Settings::Load();
			StartFrameLoop();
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

// OG F4SE (0.6.x) calls Query before Load. NG/AE F4SE use F4SEPlugin_Version instead.
F4SE_PLUGIN_QUERY(const F4SE::QueryInterface* a_f4se, F4SE::PluginInfo* a_info)
{
	a_info->infoVersion = F4SE::PluginInfo::kVersion;
	a_info->name = "DynamicHeight";
	a_info->version = 140;  // 1.4.0

	if (a_f4se->IsEditor()) {
		return false;
	}
	return a_f4se->RuntimeVersion() == F4SE::RUNTIME_1_10_163;
}

F4SE_PLUGIN_LOAD(const F4SE::LoadInterface* a_f4se)
{
	F4SE::Init(a_f4se);

	if (!F4SE::GetMessagingInterface()->RegisterListener(MessageHandler)) {
		REX::ERROR("Could not register message listener");
		return false;
	}

	REX::INFO("DynamicHeight loaded on Fallout 4 {}", a_f4se->RuntimeVersion().string());
	return true;
}
