// Run with GLIDE4DESK_FOLLOW_IP set on a paired Windows test machine.
#define SDL_MAIN_HANDLED
#include "../../app/streaming/glidefocus.h"
#include <QCoreApplication>
#include <cstdio>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_EVENTS) < 0) return 2;
    Glide::enabled = true;
    Glide::focusHost = true;
    GlideFocusReader reader;
    reader.startForHost();
    Uint32 start = SDL_GetTicks();
    int samples = 0;
    while (SDL_GetTicks() - start < 4500) {
        SDL_Event event{};
        if (SDL_WaitEventTimeout(&event, 500) && event.type == SDL_USEREVENT &&
                event.user.code == Glide::focusEvent) {
            char code = static_cast<char>(reinterpret_cast<intptr_t>(event.user.data1));
            if (code == 'L' || code == 'R' || code == 'l' || code == 'r') ++samples;
        }
    }
    reader.stop();
    SDL_Quit();
    std::printf("Host notifications through SDL: %d\n", samples);
    return samples > 1 ? 0 : 1;
}
