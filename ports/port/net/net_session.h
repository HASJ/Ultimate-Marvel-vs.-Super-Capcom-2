/*
 * net_session.h  Whether a netplay session runs (GGPO's or GekkoNet's), for the files that only need to stay off then
 */

#ifndef NET_SESSION_H
#define NET_SESSION_H

int  netplay_session_active(void);   /* a GGPO session or a GekkoNet one (net_play.c): training stays off, its
                                        host state is in neither's rollback */

#endif
