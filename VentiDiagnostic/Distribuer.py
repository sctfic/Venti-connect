"""Crée un paquet VNT1 réservé aux cartes partageant la même clé locale."""
from pathlib import Path
import argparse
import hashlib
import os
import re
import struct
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

HERE = Path(__file__).resolve().parent
BLOCK = 4096

def pack(image, target, version, key):
    if len(key) != 32 or key not in image:
        raise ValueError("La clé locale ne correspond pas à la compilation.")
    if not 4096 <= len(image) <= 2097152 or image[0] != 0xe9 or image[12:14] != struct.pack('<H', target):
        raise ValueError("Cible ou taille invalide.")
    if image[23] != 1 or hashlib.sha256(image[:-32]).digest() != image[-32:]:
        raise ValueError("Empreinte de l’application incorrecte.")
    if target == 0 and image[2:4] != b'\x01\x30':
        raise ValueError("Mode flash inattendu.")
    if (b"version='"+version.encode()+b"'") not in image or b"/update/github" not in image:
        raise ValueError("Version ou service de mise à jour absent.")
    if not re.fullmatch(r'\d{1,3}\.\d{1,3}\.\d{1,3}',version):
        raise ValueError("Version attendue au format x.y.z.")
    nonce = os.urandom(8)
    header = struct.pack('>4sBBBBI8s',b'VNT1',target,*map(int,version.split('.')),len(image),nonce)
    aes = AESGCM(key)
    result = bytearray(header)
    for i, start in enumerate(range(0,len(image),BLOCK)):
        block = image[start:start+BLOCK]
        iv = nonce + i.to_bytes(4,'big')
        sealed = aes.encrypt(iv, block, header)
        if aes.decrypt(iv, sealed, header) != block:
            raise ValueError("Lecture de contrôle impossible.")
        result.extend(sealed)
    return bytes(result)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target', choices=['esp32','esp32s3'])
    parser.add_argument('version')
    parser.add_argument('application',type=Path)
    parser.add_argument('--out',type=Path,default=HERE.parent/'distribution')
    args=parser.parse_args()
    key=bytes.fromhex(''.join(re.findall(r'\\x([0-9a-fA-F]{2})',(HERE/'Distribution.local.h').read_text(encoding='ascii'))))
    image=args.application.read_bytes()
    data=pack(image,{'esp32':0,'esp32s3':9}[args.target],args.version,key)
    if key in data or image[:64] in data:
        raise ValueError("Contrôle de confidentialité en échec.")
    args.out.mkdir(exist_ok=True, parents=True)
    path=args.out/(args.target+'.vcu')
    temp=path.with_suffix('.vcu.tmp')
    temp.write_bytes(data)
    temp.replace(path)
    print(path.name,len(data),hashlib.sha256(data).hexdigest())

if __name__=='__main__':
    main()
