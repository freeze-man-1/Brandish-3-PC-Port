class_name PlayerFiles
## The player's own disks or CD and, for English, their own copy of the fan translation's patch (.bps), as they are or in a zip. The game's files are taken
## out of them once, into the folder "game"; from then on the disks are not needed. Nothing of the original game comes with this project.

const FOLDER := "user://work"
const NAMES := ["user disk (0) or master disk (8)", "disk 1", "disk 2", "disk 3", "disk 4", "disk 5", "disk 6", "disk 7"]
const TEXTS := "english.tsv"
const WITHOUT := "game/no_new_games"
const CD_IMAGES := ["cue", "chd", "iso", "img", "bin"]
const MOST_DISK := 2000000                     # bytes
const MOST_TEXTS := 16 << 20
const MOST_PATCH := 16 << 20
const MOST_CD := 1 << 30

## Takes what is of use among these files and folders. What is there already stays.
## Returns what went wrong, in words for the player. May run in a thread.
static func add(paths: PackedStringArray, folder := FOLDER) -> String:
	DirAccess.make_dir_recursive_absolute(folder)
	var wrong := PackedStringArray()
	var all := _files(paths, 3)
	var patches: Array[PackedByteArray] = []
	_take(all, folder, wrong, patches)
	for path in all:
		if path.get_extension().to_lower() == "zip" and (path in paths or not missing(folder).is_empty() or not can_begin(folder) or not has_texts(folder)): _unzip(path, folder, wrong, patches)
	for patch in patches:                      # last, it needs the game's files
		var said: String = Brandish3Engine.import_english(patch, ProjectSettings.globalize_path(folder))
		if said: wrong.append(said)
	return wrong[0] if wrong else ""           # what follows often comes from it
static func add_folder(from: String, folder := FOLDER) -> void: add([from], folder)

static func _take(paths: PackedStringArray, folder: String, wrong: PackedStringArray, patches: Array[PackedByteArray]) -> void:
	var to := ProjectSettings.globalize_path(folder)
	var master := PackedByteArray()
	var cds := PackedStringArray()
	for path in paths:
		var kind := path.get_extension().to_lower()
		if kind == "tsv" and size_of(path) <= MOST_TEXTS: DirAccess.copy_absolute(path, folder.path_join(TEXTS))
		elif kind == "bps" and size_of(path) <= MOST_PATCH: patches.append(FileAccess.get_file_as_bytes(path))
		elif kind in CD_IMAGES: cds.append(path)
		elif path.get_file().to_upper() == "BR3MAIN.KLB": cds.append(path.get_base_dir())
		if kind != "d88" or size_of(path) > MOST_DISK: continue
		var bytes := FileAccess.get_file_as_bytes(path)
		if Brandish3Engine.import_disk(bytes, "")[0] == 8: master = bytes      # the player's own disk 0 goes first, it has the saved games
		else: _disk(bytes, to, wrong)
	if master: _disk(master, to, wrong)
	for kind: String in CD_IMAGES + [""]:      # the list of tracks first, it leads to the music as well
		for path in cds:
			if path.get_extension().to_lower() != kind and not (kind == "" and DirAccess.dir_exists_absolute(path)): continue
			if missing(folder).is_empty() and has_cd_music(folder) and Brandish3Engine.has_untouched(to): return
			var said := Brandish3Engine.import_cd(ProjectSettings.globalize_path(path), to)
			if said and said != "?": wrong.append(said)

static func _disk(bytes: PackedByteArray, to: String, wrong: PackedStringArray) -> void:
	var said: String = Brandish3Engine.import_disk(bytes, to)[1]
	if said: wrong.append(said)
## Builds up to 8.9 kept the disk images themselves in this folder: their files are taken out once, the images stay and are not used any more.
static func from_before(folder := FOLDER) -> void:
	if missing(folder).is_empty(): return
	var old := PackedStringArray()
	for n in 8: old.append(folder.path_join("disk%d.d88" % n))
	old.append(folder.path_join("fresh.d88"))
	var there := PackedStringArray()
	for f in old: if FileAccess.file_exists(f): there.append(f)
	if there: _take(there, folder, PackedStringArray(), [])

## Only what may be of use is unpacked, into a folder of its own that goes again. The names in a zip are not trusted: only their last part counts.
static func _unzip(path: String, folder: String, wrong: PackedStringArray, patches: Array[PackedByteArray]) -> void:
	var sizes := _zip_sizes(path)
	var zip := ZIPReader.new()
	if zip.open(path) != OK: return
	var to := folder.path_join("unpacked")
	_clear(to)
	DirAccess.make_dir_recursive_absolute(to)
	var got := PackedStringArray()
	var room := 2 * MOST_CD
	for name in zip.get_files():
		var file := name.replace("\\", "/").get_file()
		var kind := file.get_extension().to_lower()
		var most := MOST_DISK if kind == "d88" or _loose(file) else MOST_TEXTS if file.to_lower() == TEXTS else MOST_PATCH if kind == "bps" else MOST_CD if kind in CD_IMAGES else -1
		if name.ends_with("/") or not file.is_valid_filename() or not sizes.has(name) or sizes[name] > mini(most, room) or got.has(to.path_join(file)): continue
		room -= sizes[name]
		var out := FileAccess.open(to.path_join(file), FileAccess.WRITE)
		if not out: continue
		var bytes := zip.read_file(name)
		if bytes.size() != sizes[name] or not out.store_buffer(bytes): wrong.append("%s: %s cannot be unpacked. Is the zip damaged or protected, or the drive full?" % [path.get_file(), file])
		else: got.append(to.path_join(file))
		out.close()
	zip.close()
	_take(got, folder, wrong, patches)
	_clear(to)

## Name and unpacked size of all entries, from the list at the end of the zip: known before anything is unpacked.
static func _zip_sizes(path: String) -> Dictionary:
	var sizes := {}
	var f := FileAccess.open(path, FileAccess.READ)
	if not f or f.get_length() < 22: return sizes
	var tail := mini(f.get_length(), 65557)
	f.seek(f.get_length() - tail)
	var end := f.get_buffer(tail)
	var at := tail - 22
	while at >= 0 and end.decode_u32(at) != 0x06054B50: at -= 1
	if at < 0: return sizes
	var size := end.decode_u32(at + 12)
	var from := end.decode_u32(at + 16)
	if size > 16 << 20 or from + size > f.get_length(): return sizes
	f.seek(from)
	var list := f.get_buffer(size)
	at = 0
	while at + 46 <= list.size() and list.decode_u32(at) == 0x02014B50:
		var letters := list.decode_u16(at + 28)
		sizes[list.slice(at + 46, at + 46 + letters).get_string_from_utf8()] = list.decode_u32(at + 24)
		at += 46 + letters + list.decode_u16(at + 30) + list.decode_u16(at + 32)
	return sizes

static func _clear(folder: String) -> void:
	if not DirAccess.dir_exists_absolute(folder): return
	for f in DirAccess.get_files_at(folder): DirAccess.remove_absolute(folder.path_join(f))
	DirAccess.remove_absolute(folder)
static func _loose(file: String) -> bool: return file.to_upper().begins_with("BR3") and file.get_extension().to_upper() in ["KLB", "KHD", "EXE"]
## Folders are replaced by what may be of use in them and in the folders inside.
static func _files(paths: PackedStringArray, deep: int) -> PackedStringArray:
	var all := PackedStringArray()
	for path in paths:
		if not DirAccess.dir_exists_absolute(path):
			all.append(path)
			continue
		var inside := PackedStringArray()
		for f in DirAccess.get_files_at(path):
			if f.get_extension().to_lower() in ["d88", "zip", "bps"] + CD_IMAGES or f.to_lower() == TEXTS or f.to_upper() == "BR3MAIN.KLB": inside.append(path.path_join(f))
		if deep > 1: for d in DirAccess.get_directories_at(path): inside.append(path.path_join(d))
		all.append_array(_files(inside, deep - 1))
	return all
static func missing(folder := FOLDER) -> PackedStringArray:
	var none := PackedStringArray()
	for n in Brandish3Engine.missing_parts(ProjectSettings.globalize_path(folder)): none.append(NAMES[n])
	return none
## Is there a copy on which nobody has played? New games begin from it.
static func can_begin(folder := FOLDER) -> bool: return Brandish3Engine.has_untouched(ProjectSettings.globalize_path(folder))
## The player has no such copy and wants to play all the same: then the start does not ask for it any more.
static func go_without(folder := FOLDER) -> void: FileAccess.open(folder.path_join(WITHOUT), FileAccess.WRITE)
static func ready(folder := FOLDER) -> bool: return missing(folder).is_empty() and (can_begin(folder) or FileAccess.file_exists(folder.path_join(WITHOUT)))
static func has_texts(folder := FOLDER) -> bool: return FileAccess.file_exists(folder.path_join(TEXTS))
static func has_cd_music(folder := FOLDER) -> bool: return FileAccess.file_exists(folder.path_join("cdmusic/BGM13.wav"))
static func size_of(path: String) -> int:
	var f := FileAccess.open(path, FileAccess.READ)
	return f.get_length() if f else 0
