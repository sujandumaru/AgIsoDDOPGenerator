//================================================================================================
/// @file firmware_loader.hpp
///
/// @brief Hands the DDOP exported by the editor to AgIsoStack++'s task controller client
/// @author Sujan Dumaru
///
/// @copyright 2026 The Open-Agriculture developers
//================================================================================================
#ifndef FIRMWARE_LOADER_HPP
#define FIRMWARE_LOADER_HPP

#include "sprayer.hpp"

#include "isobus/isobus/can_NAME.hpp"
#include "isobus/isobus/can_NAME_filter.hpp"
#include "isobus/isobus/can_internal_control_function.hpp"
#include "isobus/isobus/can_partnered_control_function.hpp"
#include "isobus/isobus/isobus_task_controller_client.hpp"

#include <cstdint>
#include <memory>
#include <vector>

/// @brief The NAME this example sprayer claims on the bus
/// @details Change the manufacturer code and the rest for your own device. The identity number must be
/// unique to each unit you build, which is why the pool's NAME is filled in at runtime.
/// @param[in] identityNumber The unit's identity number, 0 to 2097151
/// @returns The NAME to claim an address with
isobus::NAME make_sprayer_name(std::uint32_t identityNumber);

/// @brief The NAME filters that find task controller number 1 on the bus
/// @returns Filters for a partnered control function
std::vector<isobus::NAMEFilter> make_task_controller_filters();

/// @brief Copies the exported pool, with the device object's NAME set to the client's
/// @details The pool in example_ddop.h carries whatever NAME the editor saved. ISO 11783-10 wants the
/// NAME the client claims on the bus there, and the TC client checks it. The rest of the bytes are
/// kept exactly as exported.
/// @param[in] clientName The NAME the TC client claims
/// @param[out] pool The pool to upload
/// @returns true if the exported pool loaded and was written again, otherwise false
bool make_pool_for_client(const isobus::NAME &clientName, std::vector<std::uint8_t> &pool);

/// @brief Configures a TC client with the exported pool and the sprayer's callbacks, then starts it
/// @param[in] taskController The task controller to connect to
/// @param[in] sprayerECU The sprayer's own control function, which must have the NAME the pool gets
/// @param[in] sprayer The sprayer that answers the TC. It must outlive the client.
/// @param[out] pool Where the pool the client uploads is kept. The client reads it by pointer, so it
/// must outlive the client and stay unchanged while the client runs.
/// @returns The running client, or nullptr if the exported pool could not be loaded
std::shared_ptr<isobus::TaskControllerClient> start_task_controller_client(std::shared_ptr<isobus::PartneredControlFunction> taskController,
                                                                           std::shared_ptr<isobus::InternalControlFunction> sprayerECU,
                                                                           Sprayer &sprayer,
                                                                           std::vector<std::uint8_t> &pool);

#endif // FIRMWARE_LOADER_HPP
