/// @description Checks if a given tile exists in the room.
/// @param index The index of the tile to check for.
/// @returns {boolean} whether the tile exists
function tile_exists(argument0) {

	var __index = argument0;
	if (__index == -1) return false;

	return layer_get_element_type(__index) == layerelementtype_tile;


}
