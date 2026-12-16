// Lock-screen user authentication via PAM ("pardusm-kilit" service).
// Uses session user credentials (unix_chkpwd); callers must invoke off the UI thread
// because PAM inserts intentional failure delays.
#pragma once

#include <string>

namespace shell::auth {

// Returns the username of the active UID.
std::string current_username();

// Verifies `password` against `username` via PAM auth and account management.
bool verify_password(const std::string &username, const std::string &password);

}  // namespace shell::auth
