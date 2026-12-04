#ifndef DSFL_WEB_H
#define DSFL_WEB_H

#include "engine.h"

typedef struct {
    int (*render)(void *user, const Project *p, int solo, const char *path, char *err, int errLen);
    void (*busy)(void *user, const char *what, int pct);
    int (*card)(void *user, const char *path);
    void (*got)(void *user, const char *area, const char *path);
    void *user;
    int rate;
    int skin;
} WebHooks;

int web_start(int port, const char *root, const WebHooks *h, char *err, int errLen);
void web_stop(void);
void web_poll(const Project *p);
int web_running(void);
const char *web_activity(void);
int web_sending(void);
int web_receiving(void);

#endif
