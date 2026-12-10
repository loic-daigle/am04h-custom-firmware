/* TEXT OVERRIDES - change any text of the stock UI (English) without touching the resources.
 * The id is the string's number in the firmware's table (see docs/strings_en.txt).
 * Non-English languages keep their own texts. */
#include "sdk/sdk.h"

typedef struct { uint16_t id; const char *text; } str_t;

static const str_t overrides[] = {
    {6,   "Exposure"},              /* Exposure Compensation */
    {7,   "Date stamp"},            /* Date Tag */
    {15,  "1 min"},                 /* 1 mins */
    {57,  "Burst"},                 /* Burst Shooting */
    {62,  "Date stamp"},
    {61,  "Exposure"},
    {75,  "High"},                  /* image quality: High Quality / Standard / Economy */
    {78,  "Strong"},                /* sharpness: Intensive / Standard / Soft */
    {79,  "Normal"},
    {84,  "Tungsten"},              /* Tungsten lamp */
    {85,  "Fluorescent"},           /* Fluorescent lamp */
    {108, "Auto power off"},        /* Automatic shut-down */
    {109, "Screen saver"},          /* Screen Protection */
    {110, "Language"},              /* Language Settings */
    {111, "Anti-flicker"},          /* Light Source Frequency */
    {113, "Format SD card"},        /* Formatting */
    {114, "Reset settings"},        /* Default Setting */
    {116, "Off"},                   /* "Shut" */
    {117, "1 min"},
    {119, "Off"},
    {136, "Insert an SD card"},     /* PLEASE INSERT SD CARD */
    {142, "Battery low"},           /* battery Low */
    {153, "SD card full"},          /* SD Card FULL */
    {157, "SD card error, format it"},
};

const char *str_override(uint32_t lang, uint32_t id)
{
    if (lang != 0) return 0;
    for (unsigned i = 0; i < sizeof(overrides) / sizeof(overrides[0]); i++)
        if (overrides[i].id == id) return overrides[i].text;
    return 0;
}
