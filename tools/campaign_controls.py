"""Deterministic input-only campaign smoke-test route."""
def phase(t):
    for boundary,name in [(2,'Vortex opening'),(6.3,'Vortex touch aim'),(14,'Vortex walking and jumping'),
                          (20,'Vortex turn and strafe'),(25,'Vortex idle'),(30,'Vortex turning'),
                          (31,'debug map switch'),(35,'NyLeve idle'),(45,'NyLeve walking'),
                          (50,'NyLeve turning and jumping'),(54,'pause'),(60.1,'NyLeve final idle')]:
        if t<boundary:return name

def pulse(t,start,length=.20):return start<=t<start+length

def controls(t,port,device,index,button):
    if port:return 0
    keys=set()
    if 6.5<=t<14:keys.add(4)
    if pulse(t,9) or pulse(t,12):keys.add(0)
    if 14<=t<20:keys.update((7,11))
    if 25<=t<29:keys.add(10)
    if pulse(t,30):keys.update((2,3))
    if 35<=t<45:keys.add(4)
    if 45<=t<50:keys.update((7,11))
    if pulse(t,46) or pulse(t,48):keys.add(0)
    if pulse(t,50) or pulse(t,54):keys.add(3)
    if device==1:return int(button in keys)
    pointer=None
    if 2<=t<4:pointer=(96,int(35+(t-2)*65))
    if 4.2<=t<6.2:pointer=(96,int(35+(t-4.2)*65))
    if device==6 and pointer:
        if button==2:return 1
        if button==0:return int((pointer[0]+.5)/256*65536-32768)
        if button==1:return int((192+pointer[1]+.5)/384*65536-32768)
    return 0
