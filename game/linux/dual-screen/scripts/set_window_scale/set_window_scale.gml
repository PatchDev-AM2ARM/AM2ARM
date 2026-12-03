/// @description  set_window_scale(scale)
function set_window_scale(argument0) {
	// Size the window from the logical game resolution, including the optional widescreen width.
	if (os_type == os_linux && oControl.thor_profile == THOR_PROFILE_RG_DDS) {
        window_set_size(1200, 720);
        return;
    }
    var scale = max(1, argument0);
	window_set_size(round((320 + (oControl.thor_wide_space * global.widescreen_enabled)) * scale), round(240 * scale));
	// yes this hurts but it's widescreen proper, so sue me
	if (os_is_browser) window_center();



}
