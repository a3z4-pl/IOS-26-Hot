import sys, numpy as np
from PIL import Image
d=np.fromfile(sys.argv[1],dtype=np.uint8).reshape(-1,4328); t=d[:,:8].copy().view('<u8')[:,0]/1e6; r=d[:,8:].reshape(-1,1080,4)[:,:,[2,1,0]]
a=float(sys.argv[3]); b=float(sys.argv[4]); t=t-t[0]; ms=np.arange(a,b,1.0); i=np.clip(np.searchsorted(t,ms,'right')-1,0,None)
im=np.minimum(r[i].astype(int)*2,255).astype(np.uint8); im[(ms.astype(int)%100)==0,:40]=[255,0,0]; Image.fromarray(im).resize((720,len(ms)*int(sys.argv[5]) if len(sys.argv)>5 else len(ms))).save(sys.argv[2])
