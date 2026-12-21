The script/text editor provides a powerful syntax highlighting capability
modeled after a subset of Visual Studio Code. The editor has full undo capabilities
and works with UTF-8 encoded text. The ObjectTalk instance can launch ObjectTalk scripts and
has a console for output and highlighting for errors. A visual debugger is also available.

### Additional Features

- Has full undo/redo capabilities and supports native clipboard with UTF-8 encoded strings.
- Has find/replace user interface and API with full undo/redo.
- Find has options for whole word and/or case-sensitive searches.
- Has support for word wrap.
- Supports optional line folding like Visual Studio Code.
- Folding has an optional auto-hide feature (just like Visual Studio Code) that hide the markers when the cursor is not over the marker or line number.
- Provides optional autocomplete framework.
- Has optional scrollbar minimap to render cursor, selection and marker locations.
- Provides middle-mouse pan and scroll functions like CAD programs and browsers.
- Provides auto completion for paired glyphs (\[, \{, \(, \", \') (can be turned on and off).
- If auto complete is turned on, accidentally typed closing glyphs are ignored.
- If auto complete is turned on, selections can be surrounded by paired glyphs.
- Allows bracket matching and coloring (similar to Visual Studio Code) to be turned on and off.
- Supports multiple cursors and multiple selections.
- Auto indent with simplified implementation (can be turned on and off).
- Tabs to Space (and visa versa).
- Strip trailing whitespaces on save.
- Whitespace indicators for tabs and spaces (can be turned on and off).
- Shows source code differences since last save.

### Default Keyboard and Mouse Actions

- In the mappings listed below, the following modifier keys are used:
	- Ctrl: this refers to the Command key on MacOS and the Control key on Linux and Windows.
	- Alt: this refers to the Option key on MacOS and the Alt key on Linux and Windows.
	- Shift: as you would expect on all platforms.
	- If a keyboard has a left and right version of these modifiers, the meaning is not different.

- Cursor Movements:
	- Single left mouse click moves the current cursor and cancels additional cursors.
	- Arrow keys move cursor left, right, up and down.
	- PageUp and PageDown do what you expect.
	- Ctrl-UpArrow and Ctrl-DownArrow move to the start/end of the document.
	- Home and End keys move to the start/end of the line.
	- Holding down the Alt key with the left or right arrow moves a whole word on MacOS.
	- Holding down the Ctrl key with the left or right arrow moves a whole word on Linux and Windows.

- Panning and Scrolling:
	- The text scrolls automatically when you move the cursor through keyboard actions.
	- Mouse actions that extend the selections also apply auto scrolling.
	- The text in the editor can still be scrolled using those little bars that were invented in the 1970's.
	- Devices with scroll wheels or those that simulated vertical and horizontal scroll wheels (like a touch pad, a mouse with a builtin touch pad or a pen) can also scroll the text. This is actually implemented in Dear ImGui (and used by the editor) and must be supported by your backend.
	- The middle mouse button on a three-button mouse (or whatever is reported by your OS as a middle mouse button event) enters pan or scroll mode mode depending on the configuration. Pan mode is the default and you can switch this to Scroll mode by calling SetMiddleMouseScrollMode(). Calling SetMiddleMousePanMode() switches it back. The [example application](example/) uses a menu option to toggle modes.
	- In pan mode, the text is grabbed and dragged as the cursor moves and as long as the middle mouse button is down.
	- When you mouse approaches the edges of the editor window, it enters continuous panning mode and the further you move away form the window, the faster it pans.
	- Panning as described above is typical in CAD or 3D type applications.
	- In scroll mode, you can release the middle mouse button and scroll the text just like you can in some browsers.
	- Scroll mode is ended by any clicking any mouse button.
	- Panning and scrolling operate in opposite directions as they are different paradigms.
	- An optional indicator (default is on) is shown in the center of the editor window when entering pan/scroll mode. If anybody finds this annoying, it can be turned off through an API by calling SetShowPanScrollIndicatorEnabled(false).

- Cursors and Selections:
	- Alt with single left mouse click creates a new cursor on MacOS.
	- Ctrl with single left mouse click creates a new cursor on Linux and Windows.
	- Ctrl-A selects all text.
	- Ctrl-D creates a new cursor for the next instance of the current cursor's text.
	- Ctrl-Alt-D creates a new cursor for the next full word instance of the current cursor's text.
	- Ctrl-Alt-L also creates a new cursor for the next full word instance of the current cursor's text (for MacOS users as Ctrl-Alt-D toggles dock visibility).
	- Shift-Ctrl-D creates a new cursor for each instance of the current cursor's text.
	- Shift-Ctrl-Alt-D creates a new cursor for each full word instance of the current cursor's text.
	- Double left mouse clicks on a curly bracket select the content of the relevant block and replaces all previous cursors.
	- Shift + Double left mouse clicks on a curly bracket select the content of the relevant block including the brackets and replaces all previous cursors.
	- Double left mouse clicks not on a bracket or parenthesis, select a word. Adding Shift extends current selection.
	- Triple left mouse clicks select a line. Adding Shift extends current selection.
	- Dragging mouse with left mouse button selects text. Shift extends current selection.
	- Shift + Alt + dragging mouse with left mouse button selects a column of text.
	- Super-Shift-RightArrow (on MacOS) and Alt-Shift-RightArrow (on Linux and Windows) grows all selections. First the current word, than just the content of a bracketed block, than including the  brackets. Continuously hitting the key combination keeps growing the selections.
	- Super-Shift-LeftArrow (on MacOS) and Alt-Shift-LeftArrow (on Linux and Windows) shrinks all selections. First the bracketed block, that just the content of the block. Continuously hitting the key combination keeps shrinking the selections.
	- Left mouse clicking or dragging over line numbers select line(s).
	- Left mouse clicking on minimap sets the cursor the the selected position and cancels additional cursors.
	- When multiple cursors are active, hitting the ESC key cancels them.

- Clipboard Operations:
	- Ctrl-X cuts selected text or current line if no selection.
	- Ctrl-C or Ctrl-Insert copies selected text or current line if no selection.
	- Ctrl-V or Shift-Insert pastes clipboard content.
	- Ctrl-Z undoes the last action.
	- Shift-Ctrl-Z or Ctrl-Y redos the last undone action.

- Insert Text:
	- Ctrl-Enter adds line below.
	- Ctrl-Shift-Enter adds line above.

- Delete Text:
	- (shift-)Backspace key deletes glyph to the left of cursor or deletes selection(s).
	- (shift-)Delete key deletes glyph to the right of cursor or deletes selection(s).
	- Ctrl-Backspace (Alt-Backspace on MacOS) deletes the word to left of the cursor.
	- Ctrl-Delete (Alt-Delete on MacOS) deletes the word to right of the cursor.
	- Ctrl-Shift-K deletes all selected lines.

- Text Manipulation:
	- Ctrl-] indents current line or current lines.
	- Ctrl-[ de-indents current line or current lines.
	- Tab with selection indents current line or current lines.
	- Shift-Tab de-indents current line or current lines.
	- Alt-UpArrow moves current or all selected lines up.
	- Alt-DownArrow moves current or all selected lines down.
	- Ctrl-/ or Ctrl-L toggle line comments for current or selected lines if language with single line comments is specified.

- Find & Replace:
	- Ctrl-F opens the find and replace window.
	- If text is selected when Ctrl-F is hit, the selected text is used as the search term if the start and end are on the same line. Else if the cursor is in a word when Ctrl-F is hit, that word is used as the search term.
	- In all other cases, the previous search term is used.
	- When the search and replace window is visible, hitting the ESC button closes it.
	- Shift-Ctrl-F finds all instances and makes them separate cursors.
	- Ctrl-G finds the next instance of the search term.
	- When the find and replace window is disabled (see SetFindReplaceEnabled), these shortcuts are left to the application.

- AutoComplete:
	- Once configured, Ctrl-space (or custom key combination(s)) triggers a manual autocomplete (even on MacOS as Cmd-space globally triggers Spotlight searching on that platform).
	- Typing also triggers autocomplete (based on context).
	- You can configure which triggers you want (the default is for both manual and automatic (by just typing) to be active).
	- AutoComplete does not work when multiple cursors are active.

- Other:
	- Insert key toggles between insert (default) and overwrite modes.
