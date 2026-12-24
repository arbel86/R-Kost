R-Kost by R-Bell — macOS
==========================

EASIEST: use the installer (R-Kost-x.x.x-Mac.pkg).

The first time you open it, macOS may say it "cannot be opened because it is from an
unidentified developer" (R-Kost is free and not signed with a paid Apple account):
  1. Right-click (or Control-click) the .pkg  ->  Open  ->  Open.
  2. If there is no Open button: System Settings -> Privacy & Security -> scroll down ->
     "R-Kost… was blocked"  ->  Open Anyway.

MANUAL INSTALL (this zip):
  R-Kost.vst3       ->  /Library/Audio/Plug-Ins/VST3
  R-Kost.component  ->  /Library/Audio/Plug-Ins/Components
  R-Kost.app        ->  /Applications
Then remove the download "quarantine" flag (Terminal):
  sudo xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/R-Kost.vst3 /Library/Audio/Plug-Ins/Components/R-Kost.component /Applications/R-Kost.app

Then rescan plug-ins in your DAW (in Logic: restart Logic; it checks the Audio Unit once).

Instagram: @rbell.music   SoundCloud: soundcloud.com/rbellmusic
