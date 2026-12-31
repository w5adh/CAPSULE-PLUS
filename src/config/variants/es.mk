# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Capsule+ (W5ADH)
## title: Español
## summary: Capsule+ with its menus in Spanish.
##
## A release variant (make VARIANT=es). The main Capsule+ image leaves Spanish out to save memory
## (boards/dm32/config.mk); this one is the radio in Spanish: the text compiled in Spanish (the English where a string
## has none), no Language choice. Keeping both languages no longer fits the DM-32UV's flash; the English image is the
## one for English.

CONFIG_LANG_ES := n
CONFIG_LANG_DEFAULT_ES := n
CONFIG_LANG_ONLY_ES := y
# Capsule+: the Spanish image has no flash left for AES voice
CONFIG_AIR_AES := n
