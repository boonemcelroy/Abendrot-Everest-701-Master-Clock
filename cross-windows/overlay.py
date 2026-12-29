import json,os,sys
def tree(root):
    out=[]
    for d,_,fs in os.walk(root):
        if fs: out.append({"type":"directory","name":d,"contents":[{"type":"file","name":f,"external-contents":os.path.join(d,f)} for f in fs]})
    return out
N='/root/w/nuget/'
I=N+'sdk/c/Include/10.0.28000.0/'
roots=[N+'tools/lib/native/include',N+'tools/lib/native/lib/x64',I+'ucrt',I+'um',I+'shared',I+'winrt',N+'sdkx64/c/um/x64',N+'sdkx64/c/ucrt/x64']
json.dump({"version":0,"case-sensitive":"false","roots":sum((tree(r) for r in roots),[])},open('/root/w/win/vfs.yaml','w'))
