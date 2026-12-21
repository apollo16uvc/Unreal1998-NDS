"""Use UnrealMenu.uc's PlaySelectSound and PlayEnter/ModifySound samples."""
import subprocess
from pathlib import Path
import sys

if __name__ == '__main__':
    source = Path(sys.argv[1]) / 'Unreal/Sounds/Menu'
    for sample, name in [('updown3','move'), ('select4','enter')]:
        # Preserve timing, pitch and the original sample rate in Maxmod PCM8.
        subprocess.run(['ffmpeg','-loglevel','error','-y','-i',str(source/(sample+'.wav')),
                        '-ac','1','-ar','22050','-c:a','pcm_u8','-map_metadata','-1',
                        '-fflags','+bitexact','prebuilt/menu_'+name+'.wav'],check=True)
