#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
from preflight import inspect
sentence="The shared resource is referenced by two independent clients."
flags,repeats,overlaps=inspect("It is worth noting. "+sentence+" "+sentence,{"fixture":sentence})
assert flags and repeats and overlaps["fixture"]
assert inspect("A small experiment.",{"fixture":"Different content entirely."})==([],[],{"fixture":[]})
print("PASS: editorial flag, internal repeat, exact corpus overlap and clean fixture")
