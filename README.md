# R-Kost — by RBell

טראנס גייט (אפקט אודיו) על בסיס הגייט של R-Squelch. ‏VST3 ו-Standalone ב-Windows, ועוד Audio Unit ב-Mac. ‏JUCE 8 + CMake.
הממשק בנוי על התמונה ב-`assets/face.png`, והפה נפתח ונסגר עם המעטפת של הגייט.

## מה יש בפנים

- **32 צעדים** (STEPS קובע על כמה צעדים הפטרן חוזר, 1 עד 32). קליק מדליק/מכבה צעד, גרירה "צובעת".
- **RATE** מסונכרן לטמפו של ה-DAW: ‏1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32. כשה-DAW לא מנגן, הגייט רץ על שעון פנימי (הטמפו של ה-DAW או 140).
- **ADSR** לכל צעד: ‏ATTACK, DECAY, SUSTAIN, RELEASE, ו-**LENGTH** קובע כמה זמן הצעד מוחזק לפני ה-Release. הגרף מראה את הצורה על שני צעדים בטמפו הנוכחי.
- **TIE**: צעדים פתוחים צמודים מתחברים לתו אחד ארוך (בלי טריגר מחדש).
- **SWING**: מאחר כל צעד שני (100% = שאפל טריפולי).
- **DEPTH**: כמה הגייט סוגר (0% = בלי אפקט, 100% = שקט מלא).
- **STEREO**: הערוץ הימני מאחר עד צעד שלם אחרי השמאלי (פינג-פונג).
- **MIX**, **OUTPUT**, **BYPASS**.
- כלי פטרן: ‏RANDOM, ‏INVERT, הזזה שמאלה/ימינה (<< >>), ‏CLEAR.
- **28 פריסטים** (גם כ-Programs ב-DAW):
  - **R-SQUELCH** (11): ‏Gallop, Full, Trance, Offbeat, Rolling, Psy Gate, Stutter, Broken, Morse, Half, Build. הפטרנים הועתקו צעד-צעד מהקוד של R-Squelch, בהגדרות ברירת המחדל שלו (1/16, ‏Length 70%, ‏Depth 100%).
  - **Trance**: ‏16th Chop, Uplifting, Anthem Bounce (32 צעדים, Tie), Triplet Gate, Dotted Pulse, Halftime Gallop.
  - **Groove**: ‏Swing Shuffle, Tresillo Pluck, Offbeat Pluck, Stereo Ping-Pong.
  - **Pump**: ‏Sidechain Pump, Eighth Pump, Pad Swell, Tidal.
  - **FX**: ‏Glitch 32nds, Riser Build, Cut Ending, Soft Chop (50%).

## אפקטים (אחרי הגייט)

שרשרת: פורמנט ← פייזר ← פלנג'ר ← דיליי ← רוורב. כל אפקט עם כפתור ON משלו, וכולם כבויים כברירת מחדל (הפריסטים לא משנים אותם).
- **FORMANT** (VOWEL, SWEEP, MIX): פילטר תנועות A E I O U. ‏SWEEP נותן לכל צעד של הגייט להזיז את התנועה, כך שהגייט "מדבר". **בפרצוף:** הפה מקבל את צורת התנועה (O עגול, I רחב וצר...) והאות מופיעה ליד הפה.
- **PHASER** (RATE, DEPTH, FDBK, MIX). **בפרצוף:** העיניים הופכות לספירלות מהפנטות שמסתובבות בקצב של ה-LFO.
- **FLANGER** (RATE, DEPTH, FDBK, MIX). **בפרצוף:** פסים של "מסרק" שזזים (פלנג'ר הוא comb filter) ותמונה כפולה שמחליקה הצידה עם ה-LFO.
- **DELAY** (TIME מסונכרן, FDBK, MIX), פינג-פונג. **בפרצוף:** השתקפויות של הראש קופצות שמאלה וימינה, כל אחת חוזרת על פתיחת הפה של הגייט באיחור של זמן הדיליי וחלשה יותר.
- **REVERB** (SIZE, TONE, MIX). **בפרצוף:** הילה וערפל זוהר סביב הפנים, גדולים יותר עם SIZE.

הפורמנט, הדיליי והרוורב הועברו מהקוד של R-Squelch. הפייזר והפלנג'ר חדשים.

## בנייה ב-Windows

1. צריך Visual Studio Community עם **Desktop development with C++**.
2. לחיצה כפולה על `build.bat`.
3. בסיום, בתיקייה `Output`: ‏`R-Kost.exe` (עצמאי) ו-`R-Kost.vst3` (להעתיק ל-`C:\Program Files\Common Files\VST3` ולעשות Rescan).

## קובץ התקנה (Setup) ל-Windows

1. מריצים קודם את `build.bat`.
2. מתקינים פעם אחת את Inno Setup 6 (חינמי): https://jrsoftware.org/isdl.php
3. לחיצה כפולה על `make_installer.bat`. הקובץ `R-Kost-Setup-0.1.0.exe` נוצר בתיקייה `Installer`.
   הוא מתקין את ה-VST3 ל-`C:\Program Files\Common Files\VST3` ואת האפליקציה ל-`Program Files\RBell`, עם קיצור דרך ו-Uninstall.

## בנייה ל-Mac

- **דרך GitHub**: ה-workflow ב-`.github/workflows/build-mac.yml` בונה VST3, ‏AU ו-Standalone אוניברסליים, מריץ בדיקות, ‏auval ו-pluginval, ומפרסם pkg ב-Releases (כמו ב-R-Squelch).
- **על Mac**: ‏`./build_mac.sh` (צריך Xcode Command Line Tools ו-`brew install cmake`).

## בדיקות

- `RKostTests`: בדיקות למנוע הגייט (פתוח/סגור, Length, Depth, ADSR, Tie, Swing, Stereo, בלי קליקים).
- נבדק עם pluginval ברמת strictness 8 (‏VST3, ‏Linux): עבר.
- `cmake -DRKOST_SNAPSHOT=ON` בונה כלי שמצלם את הממשק לקבצי PNG (פה סגור / חצי / פתוח).

## החלפת התמונה

מחליפים את `assets/face.png`. אם הפנים במקום אחר בתמונה, מעדכנים את המספרים ב-`Geometry` בראש `Source/UI/FaceView.h` (פינות הפה, גובה קו השפתיים, הסנטר, כמה הלסת יורדת).
