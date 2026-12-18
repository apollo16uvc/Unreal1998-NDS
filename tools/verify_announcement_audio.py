"""Matched-waveform check for the original final6a announcement in mixed audio."""
import io,json,pathlib,subprocess,wave
import numpy as np
from scipy.signal import correlate,resample_poly
record=next(r for r in json.load(open('build/actor_sounds.json')) if r['reference']=='vrikers.vrikers.final6a')
with wave.open('build/audio/'+record['file']+'.wav') as f:
 source=np.frombuffer(f.readframes(f.getnframes()),dtype='<i2').astype(float);rate=f.getframerate()
source=resample_poly(source,8000,rate)
# Use a voiced one-second passage, avoiding the leading silence.
template=source[8000:16000];template-=template.mean();energy=np.dot(template,template)
results=[]
for path in ['build/vortex-memory-release-r2/video.mp4','build/vortex-audio-release-final2/video.mp4']:
 raw=subprocess.check_output(['ffmpeg','-v','error','-i',path,'-vn','-ac','1','-ar','8000','-f','s16le','pipe:1'])
 signal=np.frombuffer(raw,dtype='<i2').astype(float);sums=np.r_[0,np.cumsum(signal)];squares=np.r_[0,np.cumsum(signal*signal)]
 n=len(template);local=squares[n:]-squares[:-n]-(sums[n:]-sums[:-n])**2/n
 score=correlate(signal,template,mode='valid',method='fft')/np.sqrt(np.maximum(local*energy,1))
 at=int(np.argmax(np.abs(score)));results.append(dict(video=path,time=at/8000,correlation=float(score[at])))
pathlib.Path('build/announcement-waveform-test.json').write_text(json.dumps(results,indent=2)+'\n');print(json.dumps(results,indent=2))
