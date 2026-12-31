#pragma once
#include "coop.h"

// The dedicated server's command line for programs (ticket 260): `--admin [ADDRESS:]PORT`. Plain TCP, one line each way:
// first the token (SMW_ADMIN_TOKEN, else saves/admin-token, made on the first start), then commands as CoopCommand takes them.
bool CoopAdminOpen(const char *where);  // False: said why.
void CoopAdminPoll(CoopSession *session);
void CoopAdminClose(void);
