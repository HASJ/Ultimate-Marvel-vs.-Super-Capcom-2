/*
 * net_session.c  Whether a netplay session runs: net_play.c's (GekkoNet) or ggpo_glue.c's
 */

#include "net_session.h"
#include "ggpo_glue.h"

#ifdef MVC2_NETPLAY
#include "net_play.h"
#endif

int netplay_session_active(void) {
#ifdef MVC2_NETPLAY
    if (net_on()) {
        return 1;
    }
#endif
    return ggpo_glue_is_active();
}
