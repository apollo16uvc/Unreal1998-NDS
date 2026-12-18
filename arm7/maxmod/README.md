This directory contains the tracker player and required internal headers from
BlocksDS Maxmod 2a0568d57973bf7e1b29d7778afd894d97c627ec under the ISC
license in COPYING. The files came from the matching SDK source checkout.
The linker uses core/mas.c in place of the SDK archive's mas.c.o. The rest
of Maxmod comes from the SDK, including the SFX player and the mixer.

The Unreal DS changes are confined to the tracker Oxx sample offset and the
two DS frequency calculations in core/mas.c. They account for the 2:1
reduction in sample frames without changing note periods or pattern timing.
When updating the SDK, check this code and the mixer ABI against its Maxmod
revision before linking.
