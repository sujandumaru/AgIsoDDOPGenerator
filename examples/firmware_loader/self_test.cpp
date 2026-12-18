//================================================================================================
/// @file self_test.cpp
///
/// @brief Runs the firmware loader against AgIsoStack++'s TC server on a virtual CAN bus
/// @details The sprayer and a task controller each get a CAN channel, joined by VirtualCAN in this
/// one process, so the whole path runs with no hardware and no SocketCAN: address claim, pool
/// upload, activation, then values set and read through the exported header's constants.
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "example_ddop.h"
#include "firmware_loader.hpp"
#include "sprayer.hpp"

#include "isobus/hardware_integration/can_hardware_interface.hpp"
#include "isobus/hardware_integration/virtual_can_plugin.hpp"
#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/isobus/can_stack_logger.hpp"
#include "isobus/isobus/isobus_preferred_addresses.hpp"
#include "isobus/isobus/isobus_task_controller_server.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
	constexpr std::uint8_t SPRAYER_CHANNEL = 0;
	constexpr std::uint8_t TASK_CONTROLLER_CHANNEL = 1;
	constexpr std::uint32_t SPRAYER_IDENTITY_NUMBER = 4;
	constexpr std::uint32_t TASK_CONTROLLER_IDENTITY_NUMBER = 20;
	constexpr std::uint8_t NAME_LENGTH = 8;

	// The client waits a few seconds after its address claim before it talks to the TC
	constexpr std::chrono::seconds CONNECT_TIMEOUT(60);
	constexpr std::chrono::seconds VALUE_TIMEOUT(10);

	// Sections 1 to 8 on and 9 to 16 off, two bits per section
	constexpr std::uint32_t FIRST_HALF_ON = 0x00005555;
	constexpr std::int32_t TARGET_RATE = 20000; // mm³/m², which is 200 L/ha

	/// @brief Prints the CAN stack's errors, so a failure shows its cause
	class ConsoleLogger : public isobus::CANStackLogger
	{
	public:
		void sink_CAN_stack_log(LoggingLevel level, const std::string &text) override
		{
			static const std::array<const char *, 5> LEVEL_NAMES = { { "Debug", "Info", "Warning", "Error", "Critical" } };
			std::printf("[%s] %s\n", LEVEL_NAMES.at(static_cast<std::size_t>(level)), text.c_str());
		}
	};

	/// @brief A task controller that accepts any pool and remembers what the client sent
	class RecordingTaskController : public isobus::TaskControllerServer
	{
	public:
		RecordingTaskController(std::shared_ptr<isobus::InternalControlFunction> internalControlFunction) :
		  TaskControllerServer(internalControlFunction,
		                       1, // Booms
		                       Sprayer::NUMBER_OF_SECTIONS,
		                       0, // Position based control channels
		                       isobus::TaskControllerOptions().with_documentation().with_implement_section_control())
		{
		}

		bool activate_object_pool(std::shared_ptr<isobus::ControlFunction>, ObjectPoolActivationError &, ObjectPoolErrorCodes &, std::uint16_t &, std::uint16_t &) override
		{
			activated = true;
			return true;
		}

		bool change_designator(std::shared_ptr<isobus::ControlFunction>, std::uint16_t, const std::vector<std::uint8_t> &) override
		{
			return true;
		}

		bool deactivate_object_pool(std::shared_ptr<isobus::ControlFunction>) override
		{
			activated = false;
			return true;
		}

		bool delete_device_descriptor_object_pool(std::shared_ptr<isobus::ControlFunction>, ObjectPoolDeletionErrors &) override
		{
			std::lock_guard<std::mutex> lock(recordMutex);
			storedPool.clear();
			return true;
		}

		bool get_is_stored_device_descriptor_object_pool_by_structure_label(std::shared_ptr<isobus::ControlFunction>, const std::vector<std::uint8_t> &, const std::vector<std::uint8_t> &) override
		{
			return false; // Always ask for the pool, so the upload is tested
		}

		bool get_is_stored_device_descriptor_object_pool_by_localization_label(std::shared_ptr<isobus::ControlFunction>, const std::array<std::uint8_t, 7> &) override
		{
			return false;
		}

		bool get_is_enough_memory_available(std::uint32_t) override
		{
			return true;
		}

		void identify_task_controller(std::uint8_t) override
		{
		}

		void on_client_timeout(std::shared_ptr<isobus::ControlFunction>) override
		{
		}

		void on_process_data_acknowledge(std::shared_ptr<isobus::ControlFunction>, std::uint16_t, std::uint16_t, std::uint8_t, ProcessDataCommands) override
		{
		}

		void on_client_version_received(std::shared_ptr<isobus::ControlFunction>, std::uint8_t) override
		{
		}

		bool on_value_command(std::shared_ptr<isobus::ControlFunction>, std::uint16_t ddi, std::uint16_t elementNumber, std::int32_t value, std::uint8_t &) override
		{
			std::lock_guard<std::mutex> lock(recordMutex);
			receivedValues[std::make_pair(elementNumber, ddi)] = value;
			return true;
		}

		bool store_device_descriptor_object_pool(std::shared_ptr<isobus::ControlFunction> clientControlFunction, const std::vector<std::uint8_t> &poolData, bool appendToPool) override
		{
			std::lock_guard<std::mutex> lock(recordMutex);

			if (!appendToPool)
			{
				storedPool.clear();
			}
			storedPool.insert(storedPool.end(), poolData.begin(), poolData.end());
			client = clientControlFunction;
			return true;
		}

		/// @brief Returns the client that uploaded a pool
		/// @returns The client, or nullptr before any upload
		std::shared_ptr<isobus::ControlFunction> get_client() const
		{
			std::lock_guard<std::mutex> lock(recordMutex);
			return client;
		}

		/// @brief Returns the pool the client uploaded
		/// @returns The bytes, empty before any upload
		std::vector<std::uint8_t> get_stored_pool() const
		{
			std::lock_guard<std::mutex> lock(recordMutex);
			return storedPool;
		}

		/// @brief Returns a value the client sent, and forgets it
		/// @param[in] elementNumber The element the value is for
		/// @param[in] ddi The DDI of the value
		/// @param[out] value The value
		/// @returns true if the client has sent that value since it was last taken
		bool take_received_value(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t &value)
		{
			std::lock_guard<std::mutex> lock(recordMutex);
			auto received = receivedValues.find(std::make_pair(elementNumber, ddi));

			if (receivedValues.end() == received)
			{
				return false;
			}
			value = received->second;
			receivedValues.erase(received);
			return true;
		}

		std::atomic_bool activated = { false }; ///< Whether the client's pool is active

	private:
		mutable std::mutex recordMutex; ///< The CAN stack's thread writes the records, the test reads them
		std::shared_ptr<isobus::ControlFunction> client; ///< The client that uploaded a pool
		std::vector<std::uint8_t> storedPool; ///< The pool the client uploaded
		std::map<std::pair<std::uint16_t, std::uint16_t>, std::int32_t> receivedValues; ///< Values from the client by element and DDI
	};

	/// @brief Runs the TC server until a condition holds or time runs out
	/// @param[in] server The TC server to keep updating
	/// @param[in] timeout How long to wait
	/// @param[in] condition What to wait for
	/// @returns true if the condition held in time
	bool wait_for(RecordingTaskController &server, std::chrono::seconds timeout, const std::function<bool()> &condition)
	{
		const auto deadline = std::chrono::steady_clock::now() + timeout;

		while (!condition())
		{
			if (std::chrono::steady_clock::now() > deadline)
			{
				return false;
			}
			server.update();
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
		}
		return true;
	}

	/// @brief Returns the NAME of a task controller with TC number 1
	/// @returns The NAME
	isobus::NAME make_task_controller_name()
	{
		isobus::NAME name(0);

		name.set_arbitrary_address_capable(true);
		name.set_industry_group(static_cast<std::uint8_t>(isobus::NAME::IndustryGroup::AgriculturalAndForestryEquipment));
		name.set_device_class(static_cast<std::uint8_t>(isobus::NAME::DeviceClass::NonSpecific));
		name.set_function_code(static_cast<std::uint8_t>(isobus::NAME::Function::TaskController));
		name.set_identity_number(TASK_CONTROLLER_IDENTITY_NUMBER);
		name.set_function_instance(0);
		name.set_manufacturer_code(1407);
		return name;
	}

	/// @brief Checks the uploaded pool is the exported one, with only the NAME changed
	/// @param[in] uploaded The pool the TC received
	/// @param[in] sprayerName The NAME the sprayer claimed
	/// @returns true if the pool is right
	bool check_uploaded_pool(const std::vector<std::uint8_t> &uploaded, const isobus::NAME &sprayerName)
	{
		std::vector<std::uint8_t> expected;
		std::size_t differentBytes = 0;

		if (!make_pool_for_client(sprayerName, expected) || (expected != uploaded) || (EXAMPLE_DDOP_SIZE != uploaded.size()))
		{
			std::printf("FAIL: the TC received %u bytes, not the %u byte pool from example_ddop.h\n", static_cast<unsigned int>(uploaded.size()), EXAMPLE_DDOP_SIZE);
			return false;
		}
		for (std::size_t i = 0; i < uploaded.size(); i++)
		{
			if (EXAMPLE_DDOP_DATA[i] != uploaded[i])
			{
				differentBytes++;
			}
		}
		if (differentBytes > NAME_LENGTH)
		{
			std::printf("FAIL: %u bytes of the uploaded pool differ from example_ddop.h, more than its NAME\n", static_cast<unsigned int>(differentBytes));
			return false;
		}
		std::printf("PASS: the TC received the %u byte exported pool, with the sprayer's NAME in it\n", EXAMPLE_DDOP_SIZE);
		return true;
	}

	/// @brief Has the TC ask for a value, and checks what the sprayer answers
	/// @param[in] server The TC server
	/// @param[in] client The sprayer, as the TC sees it
	/// @param[in] elementNumber The element to ask about
	/// @param[in] ddi The DDI to ask for
	/// @param[in] expected The value the sprayer should answer
	/// @param[in] description What the value is, for the output
	/// @returns true if the sprayer answered the expected value in time
	bool check_requested_value(RecordingTaskController &server, std::shared_ptr<isobus::ControlFunction> client, std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t expected, const char *description)
	{
		std::int32_t value = 0;

		if (!server.send_request_value(client, ddi, elementNumber) ||
		    !wait_for(server, VALUE_TIMEOUT, [&]() { return server.take_received_value(elementNumber, ddi, value); }) ||
		    (expected != value))
		{
			std::printf("FAIL: the TC asked for the %s and got %ld, not %ld\n", description, static_cast<long>(value), static_cast<long>(expected));
			return false;
		}
		std::printf("PASS: the TC asked for the %s and got %ld\n", description, static_cast<long>(value));
		return true;
	}

	/// @brief Runs every check, with the CAN hardware interface already started
	/// @returns true if every check passed
	bool run_checks()
	{
		auto taskControllerECU = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(make_task_controller_name(),
		                                                                                                TASK_CONTROLLER_CHANNEL,
		                                                                                                isobus::preferred_addresses::IndustryGroup2::TaskController_MappingComputer);
		RecordingTaskController server(taskControllerECU);
		server.initialize();

		const isobus::NAME sprayerName = make_sprayer_name(SPRAYER_IDENTITY_NUMBER);
		auto sprayerECU = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(sprayerName, SPRAYER_CHANNEL);
		auto taskController = isobus::CANNetworkManager::CANNetwork.create_partnered_control_function(SPRAYER_CHANNEL, make_task_controller_filters());
		Sprayer sprayer;
		std::vector<std::uint8_t> pool; // The client reads it while it runs
		auto tcClient = start_task_controller_client(taskController, sprayerECU, sprayer, pool);
		bool passed = (nullptr != tcClient);

		if (!passed)
		{
			std::printf("FAIL: the pool in example_ddop.h could not be loaded\n");
		}
		else if (!wait_for(server, CONNECT_TIMEOUT, [&]() { return tcClient->get_is_connected() && server.activated; }))
		{
			std::printf("FAIL: the sprayer did not connect and activate its pool within %ld seconds\n", static_cast<long>(CONNECT_TIMEOUT.count()));
			passed = false;
		}
		else
		{
			std::printf("PASS: the sprayer connected and the TC activated its pool\n");
			auto client = server.get_client();

			passed = check_uploaded_pool(server.get_stored_pool(), sprayerName);

			if (passed &&
			    (!server.send_set_value(client, EXAMPLE_DDOP_DPD_SETPOINT_WORK_STATE_1_16_DDI, EXAMPLE_DDOP_DET_BOOM_ELEMENT, FIRST_HALF_ON) ||
			     !wait_for(server, VALUE_TIMEOUT, [&]() { return sprayer.get_section_on(0) && sprayer.get_section_on(7) && !sprayer.get_section_on(8); })))
			{
				std::printf("FAIL: the TC switched sections 1 to 8 on, but the sprayer did not follow\n");
				passed = false;
			}
			else if (passed)
			{
				std::printf("PASS: the TC switched sections 1 to 8 on through the boom's setpoint condensed work state\n");
			}

			if (passed &&
			    (!server.send_set_value(client, EXAMPLE_DDOP_DPD_TARGET_RATE_DDI, EXAMPLE_DDOP_DET_PRODUCT_ELEMENT, static_cast<std::uint32_t>(TARGET_RATE)) ||
			     !wait_for(server, VALUE_TIMEOUT, [&]() { return TARGET_RATE == sprayer.get_target_rate(); })))
			{
				std::printf("FAIL: the TC set the target rate, but the sprayer did not take it\n");
				passed = false;
			}
			else if (passed)
			{
				std::printf("PASS: the TC set the product's target rate to %ld\n", static_cast<long>(TARGET_RATE));
			}

			passed = passed &&
			  check_requested_value(server, client, EXAMPLE_DDOP_DET_BOOM_ELEMENT, EXAMPLE_DDOP_DPD_ACTUAL_WORK_STATE_1_16_DDI, static_cast<std::int32_t>(FIRST_HALF_ON), "boom's actual condensed work state") &&
			  check_requested_value(server, client, EXAMPLE_DDOP_DET_PRODUCT_ELEMENT, EXAMPLE_DDOP_DPD_ACTUAL_RATE_DDI, TARGET_RATE, "product's actual rate") &&
			  check_requested_value(server, client, EXAMPLE_DDOP_DET_SPRAYER_ELEMENT, EXAMPLE_DDOP_DPD_ACTUAL_WORK_STATE_DDI, 1, "sprayer's actual work state");
		}

		if (nullptr != tcClient)
		{
			tcClient->terminate();
		}
		server.terminate();
		return passed;
	}
}

int main()
{
	static ConsoleLogger logger;
	isobus::CANStackLogger::set_can_stack_logger_sink(&logger);
	// Warnings are expected here: with both ends in one process, each hears the other's frames on its own
	// channel too, and there is no VT to answer the client's language request
	isobus::CANStackLogger::set_log_level(isobus::CANStackLogger::LoggingLevel::Error);

	// Two channels on one virtual bus: what one sends, the other receives
	isobus::CANHardwareInterface::set_number_of_can_channels(2);
	isobus::CANHardwareInterface::assign_can_channel_frame_handler(SPRAYER_CHANNEL, std::make_shared<isobus::VirtualCANPlugin>("firmware_loader_self_test"));
	isobus::CANHardwareInterface::assign_can_channel_frame_handler(TASK_CONTROLLER_CHANNEL, std::make_shared<isobus::VirtualCANPlugin>("firmware_loader_self_test"));

	if (!isobus::CANHardwareInterface::start())
	{
		std::printf("FAIL: the virtual CAN bus did not start\n");
		return EXIT_FAILURE;
	}

	const bool passed = run_checks();
	isobus::CANHardwareInterface::stop();

	if (passed)
	{
		std::printf("PASS: the firmware loader works end to end\n");
	}
	return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
