#ifndef DIGITAL_INPUT_H
#define DIGITAL_INPUT_H
#include <stdbool.h>
/* Raw electrical level: true=high, false=low. No read-failure channel.
 * Context must outlive every consumer; NULL context allowed if read handles it.
 * Consumer validates read!=NULL. No polarity, debounce or board logic here.
 */
typedef struct {
    void *context;
    bool (*read)(void *context);
} DigitalInput;
#endif
