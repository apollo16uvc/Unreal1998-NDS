# R92 NyLeve transparency

In melonDS, forcing the R91 art allocation to fail reproduced the white fireplace and waterfall. Normal R91 map shortcut loads could succeed. The precise heap state of the reported run is unknown.

R92 stages tiles, sky and initial effect frames in the model bank before models load, avoiding a single 388,960-byte allocation for NyLeve art. Six independent animation buffers use 160 KiB in total, down 35 KiB. If a buffer is unavailable, the affected texture retains its transparent first frame. The release ran with all six effects advancing. A separate diagnostic build forced all six buffers off and still rendered the fire and waterfall with textures and transparency. See after.log, low.log and fault.log for texture bytes, phases and addresses at each camera.

The packer reserves index zero for transparent pixels on masked skins. The original temporary ISO extraction was unavailable, so the rebake used the local Unreal engine package UNreal.u with the NyLeve map. All 21 exported 64×64 masks matched the source masks texel for texel, including 380 transparent texels on the Manta. See skin.log. Other skins, geometry and poses were unchanged.

The release passed all 10 checkpoints on the Vortex to NyLeve route in melonDS. During 14.19 seconds moving in NyLeve the game submitted 425 frames, averaging 29.95 FPS with no GPU overflow or underflow. See metrics.txt. These measurements cover the sampled route, with no physical DS test.

The clean native SDK rebuild matched the release ROM byte for byte.
SHA-256 317c3eb3fce02f0fd9607828f2ef145ce1481520f48e2e9aa28547ede40faf9b
