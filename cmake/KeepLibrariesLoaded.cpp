// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

// Only part of the sanitizer builds. Graphics drivers are unloaded before the leak check, which then
// cannot tell whose memory it found, so the entries in Tests/lsan.supp do not match. Keeping every
// library loaded gives the check their names.
extern "C" int dlclose(void*)
{
	return 0;
}
