import argparse
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import tarfile
p=argparse.ArgumentParser()
p.add_argument("--hassmic",type=Path,required=True)
p.add_argument("--key",type=Path,default=Path("secrets/author.key"))
p.add_argument("--plugin",type=Path,default=Path("build/plugin"))
a=p.parse_args()
spec=importlib.util.spec_from_file_location("otatool",a.hassmic/"scripts/otatool.py")
ota=importlib.util.module_from_spec(spec)
spec.loader.exec_module(ota)
a.key.parent.mkdir(parents=True,exist_ok=True)
pub=a.key.with_suffix(".pub")
if not a.key.exists():
    ota.keygen(str(a.key),str(pub))
sk=ota.secret(str(a.key))
pk=sk[32:]
if ota.key_pair(sk[:32])[1]!=pk or ota.weak(pk):
    raise SystemExit("Invalid author key")
program=a.plugin.read_bytes()
m=json.loads(Path("manifest.json").read_text())
m["author_key"]=pk.hex()
m["digest"]=hashlib.blake2b(program,digest_size=32).hexdigest()
m["source"]="https://github.com/deadlypantsd/hassmic-alarms"
raw=(json.dumps(m,ensure_ascii=True,separators=(",",":"))+"\n").encode()
msg=b"hassmic plugin manifest 1\n"+raw
sig=ota.sign(sk,msg)
if not ota.check(sig,pk,msg):
    raise SystemExit("Signature verification failed")
out=Path("build")/f"{m['id']}-{m['version']}.hmp"
with tarfile.open(out,"w",format=tarfile.USTAR_FORMAT) as tar:
    for name,data,mode in [("manifest.json",raw,0o644),("manifest.sig",sig,0o644),("plugin",program,0o755),("LICENSE",Path("LICENSE").read_bytes(),0o644)]:
        info=tarfile.TarInfo(name)
        info.size=len(data)
        info.mode=mode
        tar.addfile(info,io.BytesIO(data))
print(out)
