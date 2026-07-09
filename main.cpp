#include "app.hpp"

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR cmd, int show)
{
    (void)hPrev;
    (void)cmd;
    return ui::run_application(hInst, show);
}
