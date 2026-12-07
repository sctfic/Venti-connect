"""Contrôle hors ligne de l'application Boisurel et du fichier de diagnostic."""

import argparse
import hashlib
import struct
import sys
from pathlib import Path


TAILLE_BOISUREL = 1_608_832
SHA_BOISUREL = bytes.fromhex(
    "37750d386629e05edb9528a5afbac1ead57f741afaf2e4c5e99a1458c13aa6bf"
)
ENTETE_BOISUREL = bytes.fromhex(
    "e9 06 01 30 54 34 08 40 ee 00 00 00 00 00 00 00 00 00 00 00 00 00 00 01"
)


def verifier_application(image, nom):
    """Format ESP32 sans signature ajoutée, avec somme XOR et SHA-256 intégrés."""
    def exiger(condition, motif):
        if not condition:
            raise ValueError(f"{nom} — {motif}")

    exiger(len(image) >= 24, "en-tête tronqué")
    exiger(image[0] == 0xE9 and 1 <= image[1] <= 16, "en-tête ESP invalide")
    exiger(image[12:14] == b"\0\0", "cible différente de l’ESP32 classique")
    exiger(image[2:4] == b"\x01\x30", "écart au profil Boisurel QOUT 40 MHz, 8 Mio")
    exiger(image[23] == 1, "empreinte de fin d’image non annoncée")
    position = 24
    somme = 0xEF
    segments = []
    for numero in range(image[1]):
        exiger(position + 8 <= len(image), "en-tête de segment tronqué")
        taille = struct.unpack_from("<I", image, position + 4)[0]
        position += 8
        exiger(taille % 4 == 0 and position + taille <= len(image), "segment invalide")
        segment = image[position:position + taille]
        if numero == 0:
            exiger(taille >= 256 and segment[:4] == b"\x32\x54\xcd\xab",
                   "descripteur d’application ESP-IDF absent")
            exiger(segment[4:8] == bytes(4), "version de sécurité différente de Boisurel")
        for octet in segment:
            somme ^= octet
        segments.append(segment)
        position += taille

    # La somme occupe le dernier octet d'un bloc de 16, avant le SHA-256.
    fin = (position | 15) + 1
    exiger(fin + 32 == len(image), "taille incohérente ou données supplémentaires")
    exiger(not any(image[position:fin - 1]), "remplissage invalide")
    exiger(image[fin - 1] == somme, "somme XOR invalide")
    exiger(hashlib.sha256(image[:fin]).digest() == image[fin:], "SHA-256 intégré invalide")
    return segments


def verifier_boisurel(image, partition=None):
    verifier_application(image, "Boisurel")
    if len(image) != TAILLE_BOISUREL or image[:24] != ENTETE_BOISUREL:
        raise ValueError("Boisurel — taille ou en-tête différent de la référence")
    if hashlib.sha256(image).digest() != SHA_BOISUREL:
        raise ValueError("Boisurel — le SHA-256 du fichier diffère de la référence")
    if partition is not None and partition < len(image):
        raise ValueError(f"Restauration impossible dans {partition} octets, "
                         f"il en faut au moins {len(image)}")


def verifier_diagnostic(image):
    segments = verifier_application(image, "Diagnostic")
    if not any(SHA_BOISUREL in segment for segment in segments):
        raise ValueError("Diagnostic — empreinte brute du fichier Boisurel absente des segments")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("boisurel", type=Path, nargs="?",
                        default=Path.home() / "Downloads" / "firmware.esp32.bin",
                        help="application Boisurel d’origine (par défaut dans Downloads)")
    parser.add_argument("--partition", type=lambda s: int(s, 0), metavar="OCTETS",
                        help="capacité du futur emplacement de restauration, en décimal ou 0x…")
    parser.add_argument("--diagnostic", type=Path, metavar="FICHIER",
                        help="application ESP32 à examiner pour retrouver l’empreinte brute")
    args = parser.parse_args()
    try:
        verifier_boisurel(args.boisurel.read_bytes(), args.partition)
        print(f"Boisurel conforme — ESP32 QOUT 40 MHz, 8 Mio, {TAILLE_BOISUREL} octets")
        print(f"SHA-256 du fichier complet — {SHA_BOISUREL.hex()}")
        if args.partition is None:
            print("Capacité de la partition de restauration inconnue.")
        else:
            print(f"Marge de restauration selon la taille fournie — "
                  f"{args.partition - TAILLE_BOISUREL} octets")
        if args.diagnostic is not None:
            verifier_diagnostic(args.diagnostic.read_bytes())
            print("Diagnostic — structure vérifiée et empreinte Boisurel présente en binaire.")
    except (OSError, ValueError) as erreur:
        print(f"Échec du contrôle — {erreur}", file=sys.stderr)
        return 1
    print("Contrôle hors ligne uniquement. Le démarrage, l’accès OTA, les règles de "
          "signature et le retour automatique restent à vérifier sur le matériel.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
