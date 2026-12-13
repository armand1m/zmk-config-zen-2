/*
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>

/* Switch the layer heading on the Zen screen between "LAYERS" and
 * "JIGGLER ON". Safe to call from any thread. */
void zen_status_set_jiggler(bool on);
