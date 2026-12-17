"""The Curator Creator and data installer. MIT, MadMike."""
import argparse,json,sys
from pathlib import Path
import editor_core as core

def main():
    if '--install-data' in sys.argv:
        sys.argv.remove('--install-data')
        import install_data
        install_data.main()
    elif '--recipes' in sys.argv or any(arg.lower().endswith('.curator') for arg in sys.argv[1:]):
        sys.argv=[a for a in sys.argv if a!='--recipes']
        import recipe_viewer
        recipe_viewer.main()
    else:
        import merchant_editor
        merchant_editor.main()

if __name__=='__main__':main()
