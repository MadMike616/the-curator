"""Optional Curator authoring tool. Setup is owned by the plugin DLL. MIT, MadMike."""
import argparse,json,sys
from pathlib import Path
import editor_core as core

def main():
    if '--recipes' in sys.argv or any(arg.lower().endswith('.curator') for arg in sys.argv[1:]):
        sys.argv=[a for a in sys.argv if a!='--recipes']
        import recipe_viewer
        recipe_viewer.main()
    else:
        import merchant_editor
        merchant_editor.main()

if __name__=='__main__':main()
