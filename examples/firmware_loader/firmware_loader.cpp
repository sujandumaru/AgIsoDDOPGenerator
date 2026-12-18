//================================================================================================
/// @file firmware_loader.cpp
///
/// @brief Hands the DDOP exported by the editor to AgIsoStack++'s task controller client
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#include "firmware_loader.hpp"

#include "example_ddop.h"

#include "isobus/isobus/isobus_device_descriptor_object_pool.hpp"

namespace
{
	// Open-Agriculture's manufacturer code, as in AgIsoStack++'s examples
	constexpr std::uint16_t MANUFACTURER_CODE = 1407;

	// What this sprayer tells the TC it can do. The pool has 1 boom and 16 sections.
	constexpr std::uint8_t NUMBER_OF_BOOMS = 1;
	constexpr std::uint8_t NUMBER_OF_POSITION_BASED_CONTROL_CHANNELS = 0;
	constexpr bool SUPPORTS_DOCUMENTATION = true;
	constexpr bool SUPPORTS_TC_GEO_WITHOUT_POSITION_BASED_CONTROL = false;
	constexpr bool SUPPORTS_TC_GEO_WITH_POSITION_BASED_CONTROL = false;
	constexpr bool SUPPORTS_PEER_CONTROL_ASSIGNMENT = false;
	constexpr bool SUPPORTS_IMPLEMENT_SECTION_CONTROL = true;
}

isobus::NAME make_sprayer_name(std::uint32_t identityNumber)
{
	isobus::NAME name(0);

	name.set_arbitrary_address_capable(true);
	name.set_industry_group(static_cast<std::uint8_t>(isobus::NAME::IndustryGroup::AgriculturalAndForestryEquipment));
	name.set_device_class(static_cast<std::uint8_t>(isobus::NAME::DeviceClass::Sprayer));
	name.set_function_code(static_cast<std::uint8_t>(isobus::NAME::Function::RateControl));
	name.set_identity_number(identityNumber);
	name.set_ecu_instance(0);
	name.set_function_instance(0);
	name.set_device_class_instance(0);
	name.set_manufacturer_code(MANUFACTURER_CODE);
	return name;
}

std::vector<isobus::NAMEFilter> make_task_controller_filters()
{
	return {
		isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionCode, static_cast<std::uint8_t>(isobus::NAME::Function::TaskController)),
		isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionInstance, 0), // TC number 1
		isobus::NAMEFilter(isobus::NAME::NAMEParameters::IndustryGroup, static_cast<std::uint8_t>(isobus::NAME::IndustryGroup::AgriculturalAndForestryEquipment)),
		isobus::NAMEFilter(isobus::NAME::NAMEParameters::DeviceClass, static_cast<std::uint8_t>(isobus::NAME::DeviceClass::NonSpecific))
	};
}

bool make_pool_for_client(const isobus::NAME &clientName, std::vector<std::uint8_t> &pool)
{
	isobus::DeviceDescriptorObjectPool ddop(EXAMPLE_DDOP_TC_VERSION);
	bool loaded = false;

	pool.clear();

	// NAME(0) accepts whatever NAME the editor saved in the pool
	if (ddop.deserialize_binary_object_pool(EXAMPLE_DDOP_DATA, EXAMPLE_DDOP_SIZE, isobus::NAME(0)))
	{
		auto device = ddop.get_object_by_id(EXAMPLE_DDOP_DVC_AGISOSTACK_UNITTEST_ID);

		if ((nullptr != device) && (isobus::task_controller_object::ObjectTypes::Device == device->get_object_type()))
		{
			std::static_pointer_cast<isobus::task_controller_object::DeviceObject>(device)->set_iso_name(clientName.get_full_name());
			loaded = ddop.generate_binary_object_pool(pool);
		}
	}
	return loaded;
}

std::shared_ptr<isobus::TaskControllerClient> start_task_controller_client(std::shared_ptr<isobus::PartneredControlFunction> taskController,
                                                                           std::shared_ptr<isobus::InternalControlFunction> sprayerECU,
                                                                           Sprayer &sprayer,
                                                                           std::vector<std::uint8_t> &pool)
{
	if ((nullptr == sprayerECU) || !make_pool_for_client(sprayerECU->get_NAME(), pool))
	{
		return nullptr;
	}

	auto client = std::make_shared<isobus::TaskControllerClient>(taskController, sprayerECU, nullptr);

	// The binary pointer overload of configure: the client uploads these bytes as they are. The
	// shared_ptr<vector> overload is not used because, up to at least AgIsoStack++ d29e670, the client
	// stops partway through uploading a pool given that way.
	client->configure(pool.data(),
	                  static_cast<std::uint32_t>(pool.size()),
	                  NUMBER_OF_BOOMS,
	                  Sprayer::NUMBER_OF_SECTIONS,
	                  NUMBER_OF_POSITION_BASED_CONTROL_CHANNELS,
	                  SUPPORTS_DOCUMENTATION,
	                  SUPPORTS_TC_GEO_WITHOUT_POSITION_BASED_CONTROL,
	                  SUPPORTS_TC_GEO_WITH_POSITION_BASED_CONTROL,
	                  SUPPORTS_PEER_CONTROL_ASSIGNMENT,
	                  SUPPORTS_IMPLEMENT_SECTION_CONTROL);
	client->add_request_value_callback(Sprayer::request_value_callback, &sprayer);
	client->add_value_command_callback(Sprayer::value_command_callback, &sprayer);
	client->initialize(true);
	return client;
}
