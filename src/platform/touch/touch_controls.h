#ifndef SMW_TOUCH_CONTROLS_H_
#define SMW_TOUCH_CONTROLS_H_
#include <SDL.h>
#include <stdbool.h>

// False for devices that are not really gamepads, which the game leaves alone.
bool TouchPadIsUsable(int device_index);
// For SDL_CONTROLLERDEVICEADDED: a real pad replaces the touch one. Returns the device index to open, which may have
// moved; *dropped is the instance id of the touch pad that went away, or -1.
int TouchPadAdded(int device_index, SDL_JoystickID *dropped);
void TouchControlsEvent(SDL_Window *window, const SDL_Event *event);
// Draws the controls over the frame, before SDL_RenderPresent.
void TouchControlsDraw(SDL_Renderer *renderer);

#endif  // SMW_TOUCH_CONTROLS_H_
