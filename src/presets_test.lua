-- Tests the built-in mappings with the real plugins. Run it with run-reaper-tests.sh, which starts a throwaway REAPER.

local result_path = os.getenv("REAPER_TEST_RESULT")
local filter = os.getenv("REAPER_TEST_FILTER") or ""

local FIRST_GRID_ENCODER = 33
local COLUMNS = 8

-- The name of the mapping, and what REAPER finds the plugin by.
-- bands is how many the plugin has at the start, when that is less than the mapping has.
-- names are those that commands have to find.
local plugins = {
  {"Pro-C 2", "Pro-C 2 (FabFilter)"},
  {"Pro-C 3", "Pro-C 3 (FabFilter)", names = {
    [1] = "Threshold", [2] = "Ratio", [3] = "Attack", [4] = "Release",
    [5] = "Hold", [6] = "Knee", [7] = "Dry Gain", [8] = "Wet Gain",
    [9] = "Auto Threshold",
    [17] = "Style", [18] = "Style", [19] = "Auto Gain", [20] = "Auto Release", [21] = "Character", [22] = "Character",
    [33] = "Threshold", [40] = "Wet Gain",
    [41] = "Range", [42] = "Lookahead", [43] = "Character Drive", [44] = "Stereo Link",
    [45] = "Side Chain Level", [46] = "Mix", [47] = "Input Level", [48] = "Output Level",
    [49] = "Side Chain EQ Band 1 Frequency", [54] = "Side Chain EQ Band 6 Frequency",
    [57] = "Side Chain EQ Band 1 Gain", [62] = "Side Chain EQ Band 6 Gain",
  }},
  {"Pro-DS", "Pro-DS (FabFilter)"},
  {"Pro-G", "Pro-G (FabFilter)"},
  {"Pro-L 2", "Pro-L 2 (FabFilter)"},
  {"Pro-MB", "Pro-MB (FabFilter)"},
  {"Pro-Q 3", "Pro-Q 3 (FabFilter)"},
  {"Pro-Q 4", "Pro-Q 4 (FabFilter)", names = {
    [1] = "Band 1 Frequency", [2] = "Band 1 Gain", [3] = "Band 1 Q", [4] = "Band 1 Dynamic Range",
    [5] = "Band 1 Threshold", [6] = "Band 1 Attack", [7] = "Band 1 Release", [8] = "Band 1 Spectral Density",
    [9] = "Band 1 Used", [10] = "Band 1 Gain", [11] = "Band 1 Enabled", [12] = "Band 1 Dynamics Enabled",
    [13] = "Band 1 Dynamics Auto", [16] = "Band 1 Spectral Enabled",
    [19] = "Band 1 Shape", [20] = "Band 1 Shape", [21] = "Band 1 Slope", [22] = "Band 1 Slope",
    [23] = "Band 1 Stereo Placement", [24] = "Band 1 Stereo Placement",
    [33] = "Band 1 Frequency", [40] = "Band 8 Frequency", [41] = "Band 1 Gain", [48] = "Band 8 Gain",
    [49] = "Band 1 Q", [56] = "Band 8 Q", [57] = "Band 1 Dynamic Range", [64] = "Band 8 Dynamic Range",
  }},
  {"ReEQ", "JS: ReEQ/ReEQ.jsfx"},
  {"ReEQ2", "JS: ReEQ2/ReEQ2.jsfx", names = {
    [1] = "Filter1 Frequency", [2] = "Filter1 Gain", [3] = "Filter1 Q", [4] = "Filter1 Dynamic Range",
    [5] = "Filter1 Dynamic Threshold", [6] = "Filter1 Dynamic Attack", [7] = "Filter1 Dynamic Release",
    [8] = "Filter1 Dynamic Ratio",
    [9] = "Filter1 Mode", [10] = "Filter1 Gain", [11] = "Filter1 Mode", [12] = "Filter1 Dynamic",
    [19] = "Filter1 Type", [20] = "Filter1 Type", [21] = "Filter1 Slope", [22] = "Filter1 Slope",
    [23] = "Filter1 Group", [24] = "Filter1 Group",
    [33] = "Filter1 Frequency", [48] = "Filter8 Gain", [56] = "Filter8 Q", [64] = "Filter8 Dynamic Range",
  }},
  {"ReaComp", "ReaComp (Cockos)"},
  {"ReaEQ", "ReaEQ (Cockos)", bands = 5, names = {
    [1] = "Freq-Low Shelf", [33] = "Freq-Low Shelf", [34] = "Freq-Band 2", [44] = "Gain-High Shelf 4",
    [53] = "BW-High Pass 5",
  }},
  {"ReaEQ (ReaPlugs Edition)", "ReaEQ (ReaPlugs Edition)"},
  {"ReaGate", "ReaGate (Cockos)"},
  {"ReaLimit", "ReaLimit (Cockos)"},
  {"ReaXcomp", "ReaXcomp (Cockos)", bands = 4},
}

-- The commands of each mapping, as Fab_Dump() writes them
local function read_mappings()
  local folder = reaper.GetResourcePath() .. "/Scripts"
  reaper.RecursiveCreateDirectory(folder, 0)
  reaper.Fab_Dump()
  local name = assert(reaper.EnumerateFiles(folder, 0), "Fab_Dump wrote no file")
  local mappings = {}
  for line in io.lines(folder .. "/" .. name) do
    local mapping, command = line:match('^reaper%.Fab_Map%("(.-)", (%d+),')
    mappings[mapping] = mappings[mapping] or {}
    table.insert(mappings[mapping], tonumber(command))
  end
  return mappings
end

local function add_plugin(name)
  reaper.InsertTrackAtIndex(0, false)
  local track = reaper.GetTrack(0, 0)
  reaper.SetOnlyTrackSelected(track)
  assert(reaper.TrackFX_AddByName(track, name, false, -1) == 0, "REAPER has no " .. name)
  return track
end

-- Every command finds a parameter, and moves it in at least one direction.
local function check_plugin(plugin, commands)
  assert(commands, "there is no such mapping")
  local track = add_plugin(plugin[2])
  local problems = {}
  for command, name in pairs(plugin.names or {}) do
    local found, _, parameter = reaper.Fab_Get(command)
    local _, other = reaper.TrackFX_GetParamName(track, 0, found and parameter or -1)
    if other ~= name then problems[#problems + 1] = ("command %d finds %q, not %s"):format(command, other, name) end
  end
  for _, command in ipairs(commands) do
    local column = (command - FIRST_GRID_ENCODER) % COLUMNS + 1
    local is_missing_band = command >= FIRST_GRID_ENCODER and plugin.bands and column > plugin.bands
    local found, _, parameter = reaper.Fab_Get(command)
    if not found and not is_missing_band then
      problems[#problems + 1] = ("command %d finds no parameter"):format(command)
    elseif found and parameter >= 0 then
      -- Not at an end, where it can't move on, and not in the middle, where inverting changes nothing
      local _, minimum, maximum = reaper.TrackFX_GetParamEx(track, 0, parameter)
      reaper.TrackFX_SetParam(track, 0, parameter, minimum + (maximum - minimum) * 0.4)
      local value = reaper.TrackFX_GetParam(track, 0, parameter)
      reaper.Fab_Do(command, 10)
      local is_moved = reaper.TrackFX_GetParam(track, 0, parameter) ~= value
      reaper.Fab_Do(command, 118)
      if not is_moved and reaper.TrackFX_GetParam(track, 0, parameter) == value then
        local _, name = reaper.TrackFX_GetParamName(track, 0, parameter)
        problems[#problems + 1] = ("command %d doesn't move %s"):format(command, name)
      end
    end
  end
  reaper.DeleteTrack(track)
  assert(#problems == 0, table.concat(problems, "; "))
end

-- Runner ------------------------------------------------------------------------------------------

local function write(text)
  local file = assert(io.open(result_path, "w"))
  file:write(text)
  file:close()
end

local missing = {}
for name in (os.getenv("REAFAB_TEST_MISSING") or ""):gmatch("[^\r\n]+") do missing[name] = true end

local function run()
  local mappings = read_mappings()
  local results = {}
  for _, plugin in ipairs(plugins) do
    local name = plugin[1]
    local commands = mappings[name]
    mappings[name] = nil
    if not missing[name] and name:find(filter) then
      local ok, message = pcall(check_plugin, plugin, commands)
      results[#results + 1] = ok and "PASS " .. name or ("FAIL %s: %s"):format(name, message)
    end
  end
  for name in pairs(mappings) do
    results[#results + 1] = ("FAIL %s: this test doesn't know the mapping"):format(name)
  end
  write(table.concat(results, "\n") .. "\n")
end
reaper.defer(run)
