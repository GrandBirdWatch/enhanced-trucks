#pragma once
#include "Native.h"

// GTA VI 1.0.2.1 signatures adapted from ScriptHook VI NativeDB via the 0.13 SDK.
// https://github.com/modpapi/scripthook-vi (CC BY 4.0, https://creativecommons.org/licenses/by/4.0/)
// This subset binds the corresponding hashes from the VISE native catalog.

namespace CAM {
inline constexpr game::Native<BOOL> IS_SCREEN_FADED_OUT{vise::natives::CAMERA::IS_SCREEN_FADED_OUT};
inline constexpr game::Native<BOOL> IS_SCREEN_FADING_OUT{vise::natives::CAMERA::IS_SCREEN_FADING_OUT};
}

namespace DLC {
inline constexpr game::Native<BOOL> GET_IS_LOADING_SCREEN_ACTIVE{vise::natives::DLC::GET_IS_LOADING_SCREEN_ACTIVE};
}

namespace ENTITY {
inline constexpr game::Native<BOOL, Entity> DOES_ENTITY_EXIST{vise::natives::ENTITY::DOES_ENTITY_EXIST};
inline constexpr game::Native<void, Entity, BOOL> FREEZE_ENTITY_POSITION{vise::natives::ENTITY::FREEZE_ENTITY_POSITION};
inline constexpr game::Native<Entity, Entity> GET_ENTITY_ATTACHED_TO{vise::natives::ENTITY::GET_ENTITY_ATTACHED_TO};
inline constexpr game::Native<int, Entity, int> GET_ENTITY_BONE_INDEX_BY_NAME{vise::natives::ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME};
inline constexpr game::Native<BOOL, Entity> GET_ENTITY_COLLISION_DISABLED{vise::natives::ENTITY::GET_ENTITY_COLLISION_DISABLED};
inline constexpr game::Native<Vector3, Entity> GET_ENTITY_FORWARD_VECTOR{vise::natives::ENTITY::GET_ENTITY_FORWARD_VECTOR};
inline constexpr game::Native<float, Entity> GET_ENTITY_HEADING{vise::natives::ENTITY::GET_ENTITY_HEADING};
inline constexpr game::Native<float, Entity> GET_ENTITY_SPEED{vise::natives::ENTITY::GET_ENTITY_SPEED};
inline constexpr game::Native<Vector3, Entity, Vector3> GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS{vise::natives::ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS};
inline constexpr game::Native<Vector3, Entity, Vector3> GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS{vise::natives::ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS};
inline constexpr game::Native<BOOL, Entity> IS_ENTITY_ATTACHED{vise::natives::ENTITY::IS_ENTITY_ATTACHED};
inline constexpr game::Native<BOOL, Entity, Entity> IS_ENTITY_ATTACHED_TO_ENTITY{vise::natives::ENTITY::IS_ENTITY_ATTACHED_TO_ENTITY};
inline constexpr game::Native<BOOL, Entity> IS_ENTITY_A_VEHICLE{vise::natives::ENTITY::IS_ENTITY_A_VEHICLE};
inline constexpr game::Native<BOOL, Entity> IS_ENTITY_DEAD{vise::natives::ENTITY::IS_ENTITY_DEAD};
inline constexpr game::Native<BOOL, Entity> IS_ENTITY_IN_WATER{vise::natives::ENTITY::IS_ENTITY_IN_WATER};
inline constexpr game::Native<BOOL, Entity, int, int, int> IS_ENTITY_PLAYING_ANIM{vise::natives::ENTITY::IS_ENTITY_PLAYING_ANIM};
inline constexpr game::Native<void, Entity, int, BOOL> SET_ENTITY_ALPHA{vise::natives::ENTITY::SET_ENTITY_ALPHA};
inline constexpr game::Native<void, Entity, BOOL, BOOL, BOOL> SET_ENTITY_COLLISION{vise::natives::ENTITY::SET_ENTITY_COLLISION};
inline constexpr game::Native<void, Entity, Vector3, BOOL, BOOL, BOOL, float> SET_ENTITY_COORDS_NO_OFFSET{vise::natives::ENTITY::SET_ENTITY_COORDS_NO_OFFSET};
inline constexpr game::Native<void, Entity, Entity, BOOL> SET_ENTITY_NO_COLLISION_ENTITY{vise::natives::ENTITY::SET_ENTITY_NO_COLLISION_ENTITY};
inline constexpr game::Native<void, Entity, Vector3, int, BOOL> SET_ENTITY_ROTATION{vise::natives::ENTITY::SET_ENTITY_ROTATION};
inline constexpr game::Native<void, Entity, BOOL> SET_ENTITY_VISIBLE{vise::natives::ENTITY::SET_ENTITY_VISIBLE};
}

namespace INVENTORY {
inline constexpr game::Native<int, Entity> _INVENTORY_GET_INVENTORY_ID_FROM_PED{vise::natives::INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED};
inline constexpr game::Native<int, int, Hash, BOOL> _INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID{vise::natives::INVENTORY::_INVENTORY_GET_ITEM_QUANTITY_WITH_ITEMID};
}

namespace MISC {
inline constexpr game::Native<float> GET_FRAME_TIME{vise::natives::MISC::GET_FRAME_TIME};
inline constexpr game::Native<BOOL, Vector3, Any, Any> GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD{vise::natives::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD};
inline constexpr game::Native<BOOL, Vector3, float, BOOL, BOOL, BOOL, BOOL, BOOL, Entity, BOOL> IS_POSITION_OCCUPIED{vise::natives::MISC::IS_POSITION_OCCUPIED};
}

namespace OBJECT {
inline constexpr game::Native<void, Any> DELETE_OBJECT{vise::natives::OBJECT::DELETE_OBJECT};
}

namespace PAD {
inline constexpr game::Native<void, int, Hash, BOOL> DISABLE_CONTROL_ACTION{vise::natives::PAD::DISABLE_CONTROL_ACTION};
inline constexpr game::Native<BOOL, int, Hash> IS_CONTROL_JUST_PRESSED{vise::natives::PAD::IS_CONTROL_JUST_PRESSED};
inline constexpr game::Native<BOOL, int, Hash> IS_CONTROL_PRESSED{vise::natives::PAD::IS_CONTROL_PRESSED};
}

namespace PATHFIND {
inline constexpr game::Native<BOOL, Vector3, Any, Any, int, float, BOOL> GET_CLOSEST_VEHICLE_NODE_WITH_HEADING{vise::natives::PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING};
inline constexpr game::Native<BOOL, Vector3, Entity> IS_POINT_ON_ROAD{vise::natives::PATH::IS_POINT_ON_ROAD};
}

namespace PED {
inline constexpr game::Native<void, Entity, Any> GET_PED_NEARBY_VEHICLES{vise::natives::PED::GET_PED_NEARBY_VEHICLES};
inline constexpr game::Native<Entity, Entity, BOOL> GET_VEHICLE_PED_IS_ENTERING{vise::natives::PED::GET_VEHICLE_PED_IS_ENTERING};
inline constexpr game::Native<Entity, Entity, BOOL> GET_VEHICLE_PED_IS_USING{vise::natives::PED::GET_VEHICLE_PED_IS_USING};
inline constexpr game::Native<BOOL, Entity> IS_PED_A_PLAYER{vise::natives::PED::IS_PED_A_PLAYER};
inline constexpr game::Native<BOOL, Entity> IS_PED_CLIMBING{vise::natives::PED::IS_PED_CLIMBING};
inline constexpr game::Native<BOOL, Entity> IS_PED_FALLING{vise::natives::PED::IS_PED_FALLING};
inline constexpr game::Native<BOOL, Entity> IS_PED_GETTING_INTO_A_VEHICLE{vise::natives::PED::IS_PED_GETTING_INTO_A_VEHICLE};
inline constexpr game::Native<BOOL, Entity, Entity> IS_PED_IN_COMBAT{vise::natives::PED::IS_PED_IN_COMBAT};
inline constexpr game::Native<BOOL, Entity> IS_PED_JACKING{vise::natives::PED::IS_PED_JACKING};
inline constexpr game::Native<BOOL, Entity> IS_PED_ON_FOOT{vise::natives::PED::IS_PED_ON_FOOT};
inline constexpr game::Native<BOOL, Entity> IS_PED_RAGDOLL{vise::natives::PED::IS_PED_RAGDOLL};
inline constexpr game::Native<BOOL, Entity> IS_PED_SWIMMING{vise::natives::PED::IS_PED_SWIMMING};
}

namespace PHYSICS {
inline constexpr game::Native<void, Entity> ACTIVATE_PHYSICS{vise::natives::PHYSICS::ACTIVATE_PHYSICS};
}

namespace PLAYER {
inline constexpr game::Native<Entity> GET_PLAYERS_LAST_VEHICLE{vise::natives::PLAYER::GET_PLAYERS_LAST_VEHICLE};
inline constexpr game::Native<int> GET_PLAYER_INDEX{vise::natives::PLAYER::GET_PLAYER_INDEX};
inline constexpr game::Native<Entity> PLAYER_PED_ID{vise::natives::PLAYER::PLAYER_PED_ID};
}

namespace SHAPETEST {
inline constexpr game::Native<Hash, int, Any, Any, Any, Any, BOOL> GET_SHAPE_TEST_RESULT{vise::natives::SHAPETEST::GET_SHAPE_TEST_RESULT};
inline constexpr game::Native<int, Vector3, Vector3, int, Entity, int> START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE{vise::natives::SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE};
}

namespace STREAMING {
inline constexpr game::Native<BOOL, int> DOES_ANIM_DICT_EXIST{vise::natives::STREAMING::DOES_ANIM_DICT_EXIST};
inline constexpr game::Native<BOOL, int> HAS_ANIM_DICT_LOADED{vise::natives::STREAMING::HAS_ANIM_DICT_LOADED};
inline constexpr game::Native<BOOL> IS_PLAYER_SWITCH_IN_PROGRESS{vise::natives::STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS};
inline constexpr game::Native<void, int> REMOVE_ANIM_DICT{vise::natives::STREAMING::REMOVE_ANIM_DICT};
inline constexpr game::Native<void, int> REQUEST_ANIM_DICT{vise::natives::STREAMING::REQUEST_ANIM_DICT};
}

namespace TASK {
inline constexpr game::Native<int, Entity, Hash, BOOL> GET_SCRIPT_TASK_STATUS{vise::natives::TASK::GET_SCRIPT_TASK_STATUS};
inline constexpr game::Native<BOOL, Entity> IS_PED_STILL{vise::natives::TASK::IS_PED_STILL};
inline constexpr game::Native<void, Entity, Any> PLAY_ENTITY_SCRIPTED_ANIM{vise::natives::TASK::PLAY_ENTITY_SCRIPTED_ANIM};
inline constexpr game::Native<void, Entity, int> TASK_STAND_STILL{vise::natives::TASK::TASK_STAND_STILL};
inline constexpr game::Native<void, Entity, Vector3, int> TASK_TURN_PED_TO_FACE_COORD{vise::natives::TASK::TASK_TURN_PED_TO_FACE_COORD};
inline constexpr game::Native<void, Entity, Entity, Vector3, float, int, Hash, int, float, float> TASK_VEHICLE_DRIVE_TO_COORD{vise::natives::TASK::TASK_VEHICLE_DRIVE_TO_COORD};
inline constexpr game::Native<void, Entity, Entity, Vector3, float, int, float, BOOL> TASK_VEHICLE_PARK{vise::natives::TASK::TASK_VEHICLE_PARK};
}

namespace VEHICLE {
inline constexpr game::Native<int, Entity> GET_VEHICLE_NUMBER_OF_PASSENGERS{vise::natives::VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS};
inline constexpr game::Native<BOOL, Entity> IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS{vise::natives::VEHICLE::IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS};
inline constexpr game::Native<Entity, Entity> GET_DRIVER_OF_VEHICLE{vise::natives::VEHICLE::GET_DRIVER_OF_VEHICLE};
inline constexpr game::Native<Entity, Entity> GET_ENTITY_ATTACHED_TO_TOW_TRUCK{vise::natives::VEHICLE::GET_ENTITY_ATTACHED_TO_TOW_TRUCK};
inline constexpr game::Native<int, Entity> GET_NUMBER_OF_VEHICLE_DOORS{vise::natives::VEHICLE::GET_NUMBER_OF_VEHICLE_DOORS};
inline constexpr game::Native<int, Entity> GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS{vise::natives::VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS};
inline constexpr game::Native<BOOL, Entity> IS_VEHICLE_ALARM_ACTIVATED{vise::natives::VEHICLE::IS_VEHICLE_ALARM_ACTIVATED};
inline constexpr game::Native<BOOL, Entity, int> IS_VEHICLE_DOOR_FULLY_OPEN{vise::natives::VEHICLE::IS_VEHICLE_DOOR_FULLY_OPEN};
inline constexpr game::Native<void, Entity, int, BOOL, BOOL> SET_VEHICLE_DOOR_OPEN{vise::natives::VEHICLE::SET_VEHICLE_DOOR_OPEN};
inline constexpr game::Native<void, Entity, int, BOOL> SET_VEHICLE_DOOR_SHUT{vise::natives::VEHICLE::SET_VEHICLE_DOOR_SHUT};
inline constexpr game::Native<BOOL, Entity, int> _IS_VEHICLE_DOOR_BROKEN{vise::natives::VEHICLE::_IS_VEHICLE_DOOR_BROKEN};
}

namespace WEAPON {
inline constexpr game::Native<BOOL, Entity, Hash> SET_CURRENT_PED_VEHICLE_WEAPON{vise::natives::WEAPON::SET_CURRENT_PED_VEHICLE_WEAPON};
}
