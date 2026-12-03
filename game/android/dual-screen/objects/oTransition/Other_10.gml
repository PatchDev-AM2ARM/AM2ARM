if (instance_exists(oCharacter)) {
    oCharacter.x = -100;
    oCharacter.y = -100;
}

// widescreen toggle on transition load
if ((global.widescreen_enabled != oControl.widescreen) && (oControl.widescreen_switch == true)) {
    with (oControl) {
        widescreen = global.widescreen_enabled;
        if (widescreen) {
            widescreen_space = thor_wide_space;
        }
        if (global.opfullscreen == 0) {
            set_window_scale(window_get_height()/240);
            window_set_position(window_get_x()+((oControl.thor_wide_space * (0.5 - global.widescreen_enabled))*(window_get_height()/240)),window_get_y());
        }
    }
    oControl.widescreen_switch = false;
    //view_visible[2] = false;
}

room_goto(global.targetroom);

