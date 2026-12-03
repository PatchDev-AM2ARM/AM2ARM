image_speed = 0;
open = 0;
alarm[0] = random(180);
alarm[1] = 1;

nano_bubble_phase = 0;
nano_create_vent_bubble = function(_x, _y) {
    var _underwater = _y >= global.waterlevel + global.wateroffset + 6;
    if (_underwater) {
        nano_bubble_phase = (nano_bubble_phase + 1) mod 3;
        if (nano_bubble_phase == 0) return instance_create(_x, _y, oLBubble);
    }

    // oLBubble Create rolls a frame and lifetime even when it rejects the waterline.
    choose(0, 1);
    random(500);
    // Alarm 1 also rolls the vent lifetime if the bubble survived Create.
    if (_underwater) random(100);
    return noone;
};
