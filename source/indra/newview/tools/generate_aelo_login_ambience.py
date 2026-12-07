"""Recreate only the premium themes' seamless original login music."""
from generate_aelo_theme_audio import ROOT, generate as generate_audio


def generate(root=ROOT):
    generate_audio(root, login_only=True)


if __name__ == "__main__":
    generate()
