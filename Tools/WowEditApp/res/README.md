# WowEdit application resources

`ToolbarIcons.png` (the toolbar buttons: 64x64 icons, 32 per row) and `WowEdit.ico` (the application icon) come from
[Kaev/WoWEdit.GUI](https://github.com/Kaev/WoWEdit.GUI) (`WoWEdit/Resources/UIButtons.png`, `WoWEdit/Icon.ico`), a WPF
recreation of Blizzard's WoWEdit interface whose icons were taken from
[CucFlavius/wowedit_unity](https://github.com/CucFlavius/wowedit_unity). The application slices the sheet into its
toolbar image list at start-up (`ControlBars.cpp`, `LoadToolbarIcons`); the button tables in `MainFrm.cpp` name an icon
by its index in the sheet, row by row from 0.

Icons 91 and 92 (the Pathing Tool's map and the unidentified download arrow over the ground, right of the flight
paths on the main toolbar) are not from that sheet: they were cut from a screenshot of Blizzard's WoWEdit 1.9.0
toolbar, their beige background removed, and upscaled to 64x64.

WoWEdit.GUI's licence:

```
MIT License

Copyright (c) 2019 Kaev

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
