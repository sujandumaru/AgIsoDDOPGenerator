//================================================================================================
/// @file main.cpp
///
/// @brief Runs the example sprayer on a real CAN bus with the DDOP exported from the editor
/// @details Usage: firmware_loader [--interface <CAN interface>]. On Linux the interface is a
/// SocketCAN one and defaults to vcan0.
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "firmware_loader.hpp"
#include "sprayer.hpp"

#include "isobus/hardware_integration/available_can_drivers.hpp"
#include "isobus/hardware_integration/can_hardware_interface.hpp"
#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/isobus/can_stack_logger.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace
{
	std::atomic_bool running = { true };

	// Change this for every unit you build: two devices with one NAME can't share a bus
	constexpr std::uint32_t IDENTITY_NUMBER = 4;

	/// @brief Prints the CAN stack's log, so the pool upload can be followed
	class ConsoleLogger : public isobus::CANStackLogger
	{
	public:
		void sink_CAN_stack_log(LoggingLevel level, const std::string &text) override
		{
			static const std::array<const char *, 5> LEVEL_NAMES = { { "Debug", "Info", "Warning", "Error", "Critical" } };
			std::cout << "[" << LEVEL_NAMES.at(static_cast<std::size_t>(level)) << "] " << text << std::endl;
		}
	};

	void signal_handler(int)
	{
		running = false;
	}

	/// @brief Opens the platform's default CAN driver
	/// @param[in] interfaceName The SocketCAN interface on Linux, ignored elsewhere
	/// @returns The driver, or nullptr if this build has none
	std::shared_ptr<isobus::CANHardwarePlugin> create_can_driver(const std::string &interfaceName)
	{
#if defined(ISOBUS_SOCKETCAN_AVAILABLE)
		return std::make_shared<isobus::SocketCANInterface>(interfaceName);
#elif defined(ISOBUS_WINDOWSPCANBASIC_AVAILABLE)
		(void)interfaceName;
		return std::make_shared<isobus::PCANBasicWindowsPlugin>(PCAN_USBBUS1);
#elif defined(ISOBUS_MACCANPCAN_AVAILABLE)
		(void)interfaceName;
		return std::make_shared<isobus::MacCANPCANPlugin>(PCAN_USBBUS1);
#else
		(void)interfaceName;
		return nullptr;
#endif
	}

	/// @brief Prints the sections as a row of 16 marks, # for on and . for off
	/// @param[in] sprayer The sprayer to print
	/// @returns The row
	std::string describe_sections(const Sprayer &sprayer)
	{
		std::string row;

		for (std::uint8_t section = 0; section < Sprayer::NUMBER_OF_SECTIONS; section++)
		{
			row += sprayer.get_section_on(section) ? '#' : '.';
		}
		return row;
	}
}

int main(int argc, char **argv)
{
	std::string interfaceName = "vcan0";

	for (int i = 1; i < argc; i++)
	{
		if ((std::string("--interface") == argv[i]) && ((i + 1) < argc))
		{
			interfaceName = argv[++i];
		}
	}

	std::signal(SIGINT, signal_handler);

	static ConsoleLogger logger;
	isobus::CANStackLogger::set_can_stack_logger_sink(&logger);
	isobus::CANStackLogger::set_log_level(isobus::CANStackLogger::LoggingLevel::Info);

	auto canDriver = create_can_driver(interfaceName);

	if (nullptr == canDriver)
	{
		std::cout << "This build has no CAN driver for this platform. Configure it with -DCAN_DRIVER=<your driver>." << std::endl;
		return EXIT_FAILURE;
	}

	isobus::CANHardwareInterface::set_number_of_can_channels(1);
	isobus::CANHardwareInterface::assign_can_channel_frame_handler(0, canDriver);

	if (!isobus::CANHardwareInterface::start() || !canDriver->get_is_valid())
	{
		std::cout << "Could not open the CAN interface " << interfaceName << "." << std::endl;
		return EXIT_FAILURE;
	}

	auto sprayerECU = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(make_sprayer_name(IDENTITY_NUMBER), 0);
	auto taskController = isobus::CANNetworkManager::CANNetwork.create_partnered_control_function(0, make_task_controller_filters());
	Sprayer sprayer;
	std::vector<std::uint8_t> pool; // The client reads it while it runs
	auto client = start_task_controller_client(taskController, sprayerECU, sprayer, pool);

	if (nullptr == client)
	{
		std::cout << "The DDOP in example_ddop.h could not be loaded. Export it from the editor again." << std::endl;
		isobus::CANHardwareInterface::stop();
		return EXIT_FAILURE;
	}

	std::cout << "Waiting for a task controller on " << interfaceName << ". Press Ctrl+C to stop." << std::endl;

	bool wasConnected = false;
	std::string lastSections;
	std::int32_t lastTargetRate = -1;

	while (running)
	{
		const bool connected = client->get_is_connected();
		const std::string sections = describe_sections(sprayer);
		const std::int32_t targetRate = sprayer.get_target_rate();

		if (connected != wasConnected)
		{
			std::cout << (connected ? "Connected: the task controller has the pool and activated it." : "Not connected to a task controller.") << std::endl;
			wasConnected = connected;
		}
		if ((sections != lastSections) || (targetRate != lastTargetRate))
		{
			std::cout << "Sections " << sections << ", target rate " << targetRate << " mm3/m2" << std::endl;
			lastSections = sections;
			lastTargetRate = targetRate;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}

	client->terminate();
	isobus::CANHardwareInterface::stop();
	return EXIT_SUCCESS;
}
