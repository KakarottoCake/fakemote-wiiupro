/* Messages by Aroma's NotificationModule, on the TV and the GamePad. Without that module, or
 * with one that's not as known: none */
#include "message.h"
#include <coreinit/dynload.h>
#include <cstdint>

struct Color { uint8_t r, g, b, a; };
enum { INFO = 0, ERROR = 1 };
typedef int (*Add)(const char *text, int type, float seconds, float shake, Color text_color, Color background,
                   void (*finished)(uint32_t, void *), void *arg);
typedef int (*Add2)(const char *text, int type, float seconds, float shake, Color text_color, Color background,
                    void (*finished)(uint32_t, void *), void *arg, bool late);
static Add add;
static Add2 add2;

void message_init(void)
{
    static OSDynLoad_Module module; /* (kept: the module stays) */
    int (*get_version)(uint32_t *) = nullptr;
    uint32_t version = 0;

    add = nullptr;
    add2 = nullptr;
    if (OSDynLoad_Acquire("homebrew_notifications", &module) != OS_DYNLOAD_OK ||
        OSDynLoad_FindExport(module, OS_DYNLOAD_EXPORT_FUNC, "NMGetVersion", (void **)&get_version) != OS_DYNLOAD_OK ||
        get_version(&version) != 0)
        return;
    if (version == 1 && OSDynLoad_FindExport(module, OS_DYNLOAD_EXPORT_FUNC, "NMAddStaticNotification", (void **)&add) != OS_DYNLOAD_OK)
        add = nullptr;
    if (version == 2 && OSDynLoad_FindExport(module, OS_DYNLOAD_EXPORT_FUNC, "NMAddStaticNotificationV2", (void **)&add2) != OS_DYNLOAD_OK)
        add2 = nullptr;
}

void message(const char *text, float seconds, bool bad, bool late)
{
    const Color white = { 255, 255, 255, 255 }, grey = { 100, 100, 100, 255 }, red = { 237, 28, 36, 255 };
    const int type = bad ? ERROR : INFO;
    const float shake = bad ? 0.5f : 0.0f;

    if (add2)
        add2(text, type, seconds, shake, white, bad ? red : grey, nullptr, nullptr, late);
    else if (add)
        add(text, type, seconds, shake, white, bad ? red : grey, nullptr, nullptr);
}
