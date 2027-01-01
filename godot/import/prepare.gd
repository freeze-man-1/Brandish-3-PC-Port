## RecompLauncher's setup step, without a window: takes the game's files out of the player's copy and ends.
##   --headless -- --prepare --game=FILE [--disc1=FILE ... --disc7=FILE] [--clean=FILE] [--texts=FILE: the English patch]
## It prints "progress 0.4 What is done", and "wrong-input game Why" for a file that is of no use. The launcher runs it again after
## each update, also without the copy: then what is there already is enough.

const BUILD := "1"                             # another number: everybody's files are taken out of the copy again
const MARK := "game/prepared.txt"              # written last: with it all is done

static func run(options: Dictionary, folder: String) -> int:
	print("progress 0.01 Checking what is there")
	var picks := {}
	for id: String in ["game", "disc1", "disc2", "disc3", "disc4", "disc5", "disc6", "disc7", "clean", "texts"]:
		if options.get(id, ""): picks[id] = options[id]
	var mark := folder.path_join(MARK)
	var ready := PlayerFiles.missing(folder).is_empty()
	var before := FileAccess.get_file_as_string(mark).split("\n")
	if ready and before[0] == BUILD and (not picks.has("texts") or PlayerFiles.has_texts(folder)) and (not picks.has("game") or "\n".join(before) == _names(picks)):
		print("progress 1 Already built")
		return 0
	if not picks.has("game") and not ready: return _stop("The game's files are not there any more. Choose your copy of the game and set it up again.")
	for id: String in picks:
		var why := _wrong(id, picks[id])
		if why: return _refuse(id, why)
	if FileAccess.file_exists(mark): DirAccess.remove_absolute(mark)
	print("progress 0.1 Taking the game's files out of your copy")
	var main := PackedStringArray()
	for id: String in picks: if id != "clean" and id != "texts": main.append(picks[id])
	var said := PlayerFiles.add(main, folder)
	var missing := PlayerFiles.missing(folder)
	if missing: return _refuse("game", "%s Still missing: %s." % [said if said else "Not all of the game is in there.", "all disks, or the CD" if missing.size() == 8 else ", ".join(missing)])
	print("progress 0.8 Looking for a copy on which nobody has played")
	if picks.has("clean") and not PlayerFiles.can_begin(folder):
		PlayerFiles.add([picks.clean], folder)
		if not PlayerFiles.can_begin(folder): return _refuse("clean", "This one has been played on, too. Choose the master disk (8) or an untouched disk 0, or leave it out: the game then plays without new games.")
	if picks.has("texts"):
		print("progress 0.9 Reading the English translation")
		var no := PlayerFiles.add([picks.texts], folder)
		if no or not PlayerFiles.has_texts(folder): return _refuse("texts", no if no else "There is no translation for this game in there.")
	var f := FileAccess.open(mark, FileAccess.WRITE)
	if not f or not f.store_string(_names(picks)): return _stop("The game's folder cannot be written to. Is the drive full?")
	f.close()
	print("progress 1 Ready")
	return 0

static func _names(picks: Dictionary) -> String:
	var all := PackedStringArray([BUILD])
	for id: String in picks: all.append("%s %d %d %s" % [id, PlayerFiles.size_of(picks[id]), FileAccess.get_modified_time(picks[id]), str(picks[id]).get_file()])
	return "\n".join(all)

## Why this file cannot be what its row asks for. Empty: it may be.
static func _wrong(id: String, path: String) -> String:
	if not FileAccess.file_exists(path): return "The file is not there, or cannot be read."
	var kind := path.get_extension().to_lower()
	if id == "texts": return "" if kind in ["zip", "bps", "tsv"] and PlayerFiles.size_of(path) <= PlayerFiles.MOST_PATCH else "This is not the English translation (.zip or .bps)."
	if kind != "d88": return "" if id == "game" else "This is not a disk image (.d88)."
	if PlayerFiles.size_of(path) > PlayerFiles.MOST_DISK: return "This is not a disk of Brandish 3."
	var number: int = Brandish3Engine.import_disk(FileAccess.get_file_as_bytes(path), "")[0]
	if number < 0: return "This is not a disk of Brandish 3, or it is damaged."
	var wanted := [int(id.trim_prefix("disc"))] if id.begins_with("disc") else [0, 8]
	return "" if number in wanted else "This is disk %d. This row needs %s." % [number, "disk %d" % wanted[0] if wanted.size() == 1 else "the user disk (0) or the master disk (8)"]

static func _refuse(id: String, why: String) -> int:
	print("wrong-input %s %s" % [id, why])
	return 1
static func _stop(why: String) -> int:
	print(why)
	return 1
