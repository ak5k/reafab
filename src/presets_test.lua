-- Tests the built-in mappings with the real plugins. Run it with run-reaper-tests.sh, which starts a throwaway REAPER.

local result_path = os.getenv("REAPER_TEST_RESULT")
local filter = os.getenv("REAPER_TEST_FILTER") or ""

local FIRST_POT = 33
local COLUMNS = 8

-- The name of the mapping, and what REAPER finds the plugin by.
-- bands is how many the plugin has at the start, when that is less than the mapping has.
local plugins = {
  {"Pro-C 2", "Pro-C 2 (FabFilter)"},
  {"Pro-DS", "Pro-DS (FabFilter)"},
  {"Pro-G", "Pro-G (FabFilter)"},
  {"Pro-L 2", "Pro-L 2 (FabFilter)"},
  {"Pro-MB", "Pro-MB (FabFilter)"},
  {"Pro-Q 3", "Pro-Q 3 (FabFilter)"},
  {"ReEQ", "JS: ReEQ/ReEQ.jsfx"},
  {"ReaComp", "ReaComp (Cockos)"},
  {"ReaEQ", "ReaEQ (Cockos)", bands = 5},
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
  for _, command in ipairs(commands) do
    local column = (command - FIRST_POT) % COLUMNS + 1
    local is_missing_band = command >= FIRST_POT and plugin.bands and column > plugin.bands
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
    if not missing[name] and name:find(filter) then
      local ok, message = pcall(check_plugin, plugin, mappings[name])
      results[#results + 1] = ok and "PASS " .. name or ("FAIL %s: %s"):format(name, message)
    end
  end
  write(table.concat(results, "\n") .. "\n")
end
reaper.defer(run)
