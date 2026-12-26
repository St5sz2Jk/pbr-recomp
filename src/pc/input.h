#pragma once
// Speed-up, the menu button of a controller, and changing the controls. See input.cpp.
void input_update();                 // once per picture
struct Action { const char* name; unsigned long long control; };
const Action* input_actions(int* count);
const char* input_label(int action, bool controller); // the keys or buttons of an action, for the menu
void input_change(int action, bool controller);       // the next key, click or button becomes the only one of the action
void input_cancel();
bool input_waiting();                // for that key, or it came in this picture
void input_reset();
const char* input_controller();      // its name, nullptr if there is none
