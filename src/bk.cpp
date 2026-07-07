#include "bk.h"

#include <lldb/API/LLDB.h>

#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

struct bk_val_entry_t {
  lldb::SBValue value;
  std::string name;
  std::string type;
  std::string value_str;
};

struct bk_type_entry_t {
  lldb::SBType type;
  std::string name;
};

struct bk_frame_entry_t {
  std::string function;
  std::string file;
  uint32_t line;
};

struct bk_t {
  lldb::SBDebugger debugger;
  lldb::SBTarget target;
  lldb::SBProcess process;
  bk_state_t state;
  std::string stop_file;
  uint32_t stop_line;
  std::deque<bk_val_entry_t> vals;
  std::vector<bk_val_t> local_vals;
  std::deque<bk_type_entry_t> types;
  std::unordered_map<std::string, bk_type_t> type_ids;
  std::vector<bk_frame_entry_t> frames;
  uint32_t frame;
};

static bk_val_entry_t* bk_val_get(bk_t* bk, bk_val_t val) {
  if (!val || val > bk->vals.size()) return nullptr;
  return &bk->vals[val - 1];
}

static bk_val_t bk_val_push(bk_t* bk, lldb::SBValue value) {
  if (!value.IsValid()) return 0;

  const char* name = value.GetName();
  const char* type = value.GetDisplayTypeName();
  const char* scalar = value.GetValue();
  const char* summary = value.GetSummary();

  bk_val_entry_t entry;
  entry.value = value;
  entry.name = name ? name : "";
  entry.type = type ? type : "";
  entry.value_str = scalar ? scalar : (summary ? summary : "{...}");
  bk->vals.push_back(entry);
  return (bk_val_t)bk->vals.size();
}

static bk_type_entry_t* bk_type_get(bk_t* bk, bk_type_t type) {
  if (!type || type > bk->types.size()) return nullptr;
  return &bk->types[type - 1];
}

// Handles are deduped by display name so repeated lookups stay bounded and a
// type maps to one handle for the lifetime of a stop. Anonymous types get a
// fresh handle each time.
static bk_type_t bk_type_push(bk_t* bk, lldb::SBType type) {
  if (!type.IsValid()) return 0;

  const char* name = type.GetDisplayTypeName();
  std::string key = name ? name : "";
  if (!key.empty()) {
    auto found = bk->type_ids.find(key);
    if (found != bk->type_ids.end()) return found->second;
  }

  bk_type_entry_t entry;
  entry.type = type;
  entry.name = key;
  bk->types.push_back(entry);
  bk_type_t id = (bk_type_t)bk->types.size();
  if (!key.empty()) bk->type_ids[key] = id;
  return id;
}

bk_t* bk_new(void) {
  static bool initialized = false;
  if (!initialized) {
    lldb::SBDebugger::Initialize();
    initialized = true;
  }

  bk_t* bk = new bk_t();
  bk->debugger = lldb::SBDebugger::Create(false);
  bk->debugger.SetAsync(true);
  bk->state = BK_STATE_IDLE;
  bk->stop_line = 0;
  if (!bk->debugger.IsValid()) {
    delete bk;
    return nullptr;
  }
  return bk;
}

void bk_free(bk_t* bk) {
  if (!bk) return;
  if (bk->process.IsValid()) {
    bk->process.Kill();
  }
  lldb::SBDebugger::Destroy(bk->debugger);
  delete bk;
}

bool bk_load(bk_t* bk, const char* binary) {
  bk->target = bk->debugger.CreateTarget(binary);
  bk->state = bk->target.IsValid() ? BK_STATE_LOADED : BK_STATE_IDLE;
  return bk->target.IsValid();
}

uint32_t bk_bp_add(bk_t* bk, const char* file, uint32_t line) {
  if (!bk->target.IsValid()) return 0;
  lldb::SBBreakpoint bp = bk->target.BreakpointCreateByLocation(file, line);
  if (!bp.IsValid()) return 0;
  return (uint32_t)bp.GetID();
}

void bk_bp_remove(bk_t* bk, uint32_t id) {
  if (!bk->target.IsValid()) return;
  bk->target.BreakpointDelete((lldb::break_id_t)id);
}

void bk_bp_enable(bk_t* bk, uint32_t id, bool enabled) {
  if (!bk->target.IsValid()) return;
  lldb::SBBreakpoint bp = bk->target.FindBreakpointByID((lldb::break_id_t)id);
  if (!bp.IsValid()) return;
  bp.SetEnabled(enabled);
}

uint32_t bk_bp_hits(bk_t* bk, uint32_t id) {
  if (!bk->target.IsValid()) return 0;
  lldb::SBBreakpoint bp = bk->target.FindBreakpointByID((lldb::break_id_t)id);
  if (!bp.IsValid()) return 0;
  return bp.GetHitCount();
}

bool bk_launch(bk_t* bk, const char** argv, const char* cwd) {
  if (!bk->target.IsValid()) return false;
  if (bk->state == BK_STATE_RUNNING || bk->state == BK_STATE_STOPPED) return false;

  bk->process = bk->target.LaunchSimple(argv, nullptr, cwd);
  if (!bk->process.IsValid()) return false;
  bk->state = BK_STATE_RUNNING;
  return true;
}

int32_t bk_exit_code(bk_t* bk) {
  if (!bk->process.IsValid()) return 0;
  return bk->process.GetExitStatus();
}

void bk_kill(bk_t* bk) {
  if (bk->process.IsValid()) {
    bk->process.Kill();
    bk->process = lldb::SBProcess();
  }
  bk->vals.clear();
  bk->local_vals.clear();
  bk->types.clear();
  bk->type_ids.clear();
  bk->frames.clear();
  bk->frame = 0;

  lldb::SBEvent event;
  lldb::SBListener listener = bk->debugger.GetListener();
  while (listener.GetNextEvent(event)) {}

  bk->state = bk->target.IsValid() ? BK_STATE_LOADED : BK_STATE_IDLE;
}

static lldb::SBThread bk_stop_thread(bk_t* bk) {
  lldb::SBThread thread = bk->process.GetSelectedThread();
  if (!thread.IsValid()) {
    thread = bk->process.GetThreadAtIndex(0);
  }
  return thread;
}

bool bk_next(bk_t* bk) {
  if (bk->state != BK_STATE_STOPPED) return false;

  lldb::SBThread thread = bk_stop_thread(bk);
  if (!thread.IsValid()) return false;
  thread.StepOver();
  bk->state = BK_STATE_RUNNING;
  return true;
}

bool bk_step_in(bk_t* bk) {
  if (bk->state != BK_STATE_STOPPED) return false;

  lldb::SBThread thread = bk_stop_thread(bk);
  if (!thread.IsValid()) return false;
  thread.StepInto();
  bk->state = BK_STATE_RUNNING;
  return true;
}

bool bk_step_out(bk_t* bk) {
  if (bk->state != BK_STATE_STOPPED) return false;

  lldb::SBThread thread = bk_stop_thread(bk);
  if (!thread.IsValid()) return false;
  thread.StepOut();
  bk->state = BK_STATE_RUNNING;
  return true;
}

bool bk_continue(bk_t* bk) {
  if (bk->state != BK_STATE_STOPPED) return false;

  lldb::SBError err = bk->process.Continue();
  if (err.Fail()) return false;
  bk->state = BK_STATE_RUNNING;
  return true;
}

bool bk_pause(bk_t* bk) {
  if (bk->state != BK_STATE_RUNNING) return false;
  if (!bk->process.IsValid()) return false;

  bk->process.SendAsyncInterrupt();
  return true;
}

bk_state_t bk_state(bk_t* bk) {
  return bk->state;
}

static lldb::SBFrame bk_stop_frame(bk_t* bk) {
  lldb::SBThread thread = bk_stop_thread(bk);
  if (!thread.IsValid()) return lldb::SBFrame();
  return thread.GetFrameAtIndex(bk->frame);
}

static void bk_refresh_frame(bk_t* bk) {
  bk->stop_file.clear();
  bk->stop_line = 0;
  bk->vals.clear();
  bk->local_vals.clear();
  bk->types.clear();
  bk->type_ids.clear();

  lldb::SBFrame frame = bk_stop_frame(bk);
  if (!frame.IsValid()) return;

  lldb::SBLineEntry entry = frame.GetLineEntry();
  if (entry.IsValid()) {
    char path [4096] = {};
    if (entry.GetFileSpec().GetPath(path, sizeof(path))) {
      bk->stop_file = path;
    }
    bk->stop_line = entry.GetLine();
  }

  lldb::SBValueList values = frame.GetVariables(true, true, false, true);
  for (uint32_t it = 0; it < values.GetSize(); it++) {
    bk_val_t val = bk_val_push(bk, values.GetValueAtIndex(it));
    if (!val) continue;
    bk->local_vals.push_back(val);
  }
}

static void bk_refresh_stop(bk_t* bk) {
  bk->frames.clear();
  bk->frame = 0;

  lldb::SBThread thread = bk_stop_thread(bk);
  if (thread.IsValid()) {
    uint32_t num_frames = thread.GetNumFrames();
    for (uint32_t it = 0; it < num_frames; it++) {
      lldb::SBFrame frame = thread.GetFrameAtIndex(it);
      if (!frame.IsValid()) continue;

      bk_frame_entry_t entry;
      const char* function = frame.GetDisplayFunctionName();
      entry.function = function ? function : "";
      entry.line = 0;

      lldb::SBLineEntry line_entry = frame.GetLineEntry();
      if (line_entry.IsValid()) {
        char path [4096] = {};
        if (line_entry.GetFileSpec().GetPath(path, sizeof(path))) {
          entry.file = path;
        }
        entry.line = line_entry.GetLine();
      }
      bk->frames.push_back(entry);
    }
  }

  bk_refresh_frame(bk);
}

bool bk_poll(bk_t* bk) {
  if (!bk->process.IsValid()) return false;

  bool stopped = false;
  lldb::SBEvent event;
  lldb::SBListener listener = bk->debugger.GetListener();
  while (listener.GetNextEvent(event)) {
    if (!lldb::SBProcess::EventIsProcessEvent(event)) continue;

    lldb::SBProcess source = lldb::SBProcess::GetProcessFromEvent(event);
    if (source.GetProcessID() != bk->process.GetProcessID()) continue;

    lldb::StateType state = lldb::SBProcess::GetStateFromEvent(event);
    switch (state) {
      case lldb::eStateRunning: {
        bk->state = BK_STATE_RUNNING;
      } break;
      case lldb::eStateStopped: {
        if (lldb::SBProcess::GetRestartedFromEvent(event)) break;
        if (bk->process.GetState() != lldb::eStateStopped) break;
        bk->state = BK_STATE_STOPPED;
        bk_refresh_stop(bk);
        stopped = true;
      } break;
      case lldb::eStateExited:
      case lldb::eStateCrashed:
      case lldb::eStateDetached: {
        bk->state = BK_STATE_EXITED;
      } break;
      default: break;
    }
  }
  return stopped;
}

const char* bk_stop_file(bk_t* bk) {
  return bk->stop_file.c_str();
}

uint32_t bk_stop_line(bk_t* bk) {
  return bk->stop_line;
}

uint32_t bk_num_frames(bk_t* bk) {
  return (uint32_t)bk->frames.size();
}

const char* bk_frame_function(bk_t* bk, uint32_t index) {
  if (index >= bk->frames.size()) return "";
  return bk->frames[index].function.c_str();
}

const char* bk_frame_file(bk_t* bk, uint32_t index) {
  if (index >= bk->frames.size()) return "";
  return bk->frames[index].file.c_str();
}

uint32_t bk_frame_line(bk_t* bk, uint32_t index) {
  if (index >= bk->frames.size()) return 0;
  return bk->frames[index].line;
}

uint32_t bk_frame_selected(bk_t* bk) {
  return bk->frame;
}

bool bk_frame_select(bk_t* bk, uint32_t index) {
  if (bk->state != BK_STATE_STOPPED) return false;
  if (index >= bk->frames.size()) return false;

  lldb::SBThread thread = bk_stop_thread(bk);
  if (!thread.IsValid()) return false;
  thread.SetSelectedFrame(index);
  bk->frame = index;
  bk_refresh_frame(bk);
  return true;
}

uint32_t bk_num_locals(bk_t* bk) {
  return (uint32_t)bk->local_vals.size();
}

bk_var_t bk_local(bk_t* bk, uint32_t index) {
  return bk_val_var(bk, bk_local_val(bk, index));
}

bk_val_t bk_local_val(bk_t* bk, uint32_t index) {
  if (index >= bk->local_vals.size()) return 0;
  return bk->local_vals[index];
}

bk_val_t bk_val_member(bk_t* bk, bk_val_t val, const char* name) {
  bk_val_entry_t* entry = bk_val_get(bk, val);
  if (!entry || !name) return 0;
  return bk_val_push(bk, entry->value.GetChildMemberWithName(name));
}

uint32_t bk_val_num_children(bk_t* bk, bk_val_t val) {
  bk_val_entry_t* entry = bk_val_get(bk, val);
  if (!entry) return 0;
  return entry->value.GetNumChildren();
}

bk_val_t bk_val_child(bk_t* bk, bk_val_t val, uint32_t index) {
  bk_val_entry_t* entry = bk_val_get(bk, val);
  if (!entry) return 0;
  return bk_val_push(bk, entry->value.GetChildAtIndex(index));
}

bk_val_t bk_val_deref(bk_t* bk, bk_val_t val) {
  bk_val_entry_t* entry = bk_val_get(bk, val);
  if (!entry) return 0;
  if (!entry->value.TypeIsPointerType()) return 0;
  if (!entry->value.GetValueAsUnsigned()) return 0;
  return bk_val_push(bk, entry->value.Dereference());
}

uint64_t bk_val_uint(bk_t* bk, bk_val_t val) {
  bk_val_entry_t* entry = bk_val_get(bk, val);
  if (!entry) return 0;
  return entry->value.GetValueAsUnsigned();
}

bk_num_t bk_val_num(bk_t* bk, bk_val_t val) {
  bk_num_t num = {};
  bk_val_entry_t* entry = bk_val_get(bk, val);
  if (!entry) return num;

  lldb::SBType canonical = entry->value.GetType().GetCanonicalType();
  switch (canonical.GetTypeClass()) {
    case lldb::eTypeClassEnumeration: {
      num.kind = BK_NUM_S64;
      num.s = entry->value.GetValueAsSigned();
      return num;
    }
    case lldb::eTypeClassPointer:
    case lldb::eTypeClassReference: {
      num.kind = BK_NUM_U64;
      num.u = entry->value.GetValueAsUnsigned();
      return num;
    }
    case lldb::eTypeClassBuiltin: {
      switch (canonical.GetBasicType()) {
        case lldb::eBasicTypeFloat:
        case lldb::eBasicTypeDouble: {
          lldb::SBError err;
          lldb::SBData data = entry->value.GetData();
          if (data.GetByteSize() == sizeof(float)) {
            num.f = data.GetFloat(err, 0);
          }
          else if (data.GetByteSize() == sizeof(double)) {
            num.f = data.GetDouble(err, 0);
          }
          else {
            return num;
          }
          num.kind = err.Success() ? BK_NUM_F64 : BK_NUM_NONE;
          return num;
        }
        case lldb::eBasicTypeHalf:
        case lldb::eBasicTypeLongDouble:
        case lldb::eBasicTypeInvalid:
        case lldb::eBasicTypeVoid:
        case lldb::eBasicTypeNullPtr: return num;
        default: {
          if (canonical.GetTypeFlags() & lldb::eTypeIsSigned) {
            num.kind = BK_NUM_S64;
            num.s = entry->value.GetValueAsSigned();
          }
          else {
            num.kind = BK_NUM_U64;
            num.u = entry->value.GetValueAsUnsigned();
          }
          return num;
        }
      }
    }
    default: return num;
  }
}

bk_var_t bk_val_var(bk_t* bk, bk_val_t val) {
  bk_var_t var = {};
  bk_val_entry_t* entry = bk_val_get(bk, val);
  if (!entry) return var;
  var.name = entry->name.c_str();
  var.type = entry->type.c_str();
  var.value = entry->value_str.c_str();
  return var;
}

uint32_t bk_read_mem(bk_t* bk, uint64_t addr, void* buf, uint32_t len) {
  if (!bk->process.IsValid() || !len) return 0;
  lldb::SBError err;
  size_t bytes = bk->process.ReadMemory((lldb::addr_t)addr, buf, len, err);
  return err.Fail() ? 0 : (uint32_t)bytes;
}

bk_val_t bk_eval(bk_t* bk, const char* expr) {
  if (bk->state != BK_STATE_STOPPED || !expr) return 0;

  lldb::SBFrame frame = bk_stop_frame(bk);
  if (!frame.IsValid()) return 0;

  lldb::SBValue value = frame.EvaluateExpression(expr);
  if (!value.IsValid() || value.GetError().Fail()) return 0;
  return bk_val_push(bk, value);
}

bk_type_t bk_val_type(bk_t* bk, bk_val_t val) {
  bk_val_entry_t* entry = bk_val_get(bk, val);
  if (!entry) return 0;
  return bk_type_push(bk, entry->value.GetType());
}

bk_type_kind_t bk_type_kind(bk_t* bk, bk_type_t type) {
  bk_type_entry_t* entry = bk_type_get(bk, type);
  if (!entry) return BK_TYPE_OTHER;

  lldb::SBType canonical = entry->type.GetCanonicalType();
  switch (canonical.GetTypeClass()) {
    case lldb::eTypeClassPointer:
    case lldb::eTypeClassReference: return BK_TYPE_PTR;
    case lldb::eTypeClassArray:
    case lldb::eTypeClassVector: return BK_TYPE_ARRAY;
    case lldb::eTypeClassClass:
    case lldb::eTypeClassStruct:
    case lldb::eTypeClassUnion: return BK_TYPE_STRUCT;
    case lldb::eTypeClassEnumeration: return BK_TYPE_ENUM;
    case lldb::eTypeClassBuiltin: {
      switch (canonical.GetBasicType()) {
        case lldb::eBasicTypeHalf:
        case lldb::eBasicTypeFloat:
        case lldb::eBasicTypeDouble:
        case lldb::eBasicTypeLongDouble: return BK_TYPE_FLOAT;
        case lldb::eBasicTypeInvalid:
        case lldb::eBasicTypeVoid:
        case lldb::eBasicTypeNullPtr: return BK_TYPE_OTHER;
        default: return BK_TYPE_INT;
      }
    }
    default: return BK_TYPE_OTHER;
  }
}

bk_type_t bk_type_elem(bk_t* bk, bk_type_t type) {
  bk_type_entry_t* entry = bk_type_get(bk, type);
  if (!entry) return 0;

  lldb::SBType canonical = entry->type.GetCanonicalType();
  switch (canonical.GetTypeClass()) {
    case lldb::eTypeClassPointer:
    case lldb::eTypeClassReference: return bk_type_push(bk, canonical.GetPointeeType());
    case lldb::eTypeClassArray:
    case lldb::eTypeClassVector: return bk_type_push(bk, canonical.GetArrayElementType());
    default: return 0;
  }
}

uint64_t bk_type_size(bk_t* bk, bk_type_t type) {
  bk_type_entry_t* entry = bk_type_get(bk, type);
  if (!entry) return 0;
  return entry->type.GetByteSize();
}

const char* bk_type_name(bk_t* bk, bk_type_t type) {
  bk_type_entry_t* entry = bk_type_get(bk, type);
  if (!entry) return "";
  return entry->name.c_str();
}

bk_type_t bk_type_find(bk_t* bk, const char* name) {
  if (!bk->target.IsValid() || !name) return 0;
  return bk_type_push(bk, bk->target.FindFirstType(name));
}

// SBTarget::CreateValueFromAddress wants a section-backed address, which
// heap and stack addresses do not resolve to; snapshot the bytes instead.
bk_val_t bk_val_at(bk_t* bk, uint64_t addr, bk_type_t type) {
  bk_type_entry_t* entry = bk_type_get(bk, type);
  if (!entry || !bk->target.IsValid() || !bk->process.IsValid()) return 0;

  uint64_t size = entry->type.GetByteSize();
  if (!size || size > (1u << 20)) return 0;

  std::vector<uint8_t> bytes(size);
  lldb::SBError read_err;
  if (bk->process.ReadMemory((lldb::addr_t)addr, bytes.data(), size, read_err) != size || read_err.Fail()) return 0;

  lldb::SBError data_err;
  lldb::SBData data;
  data.SetData(data_err, bytes.data(), size, bk->target.GetByteOrder(), (uint8_t)bk->target.GetAddressByteSize());
  if (data_err.Fail()) return 0;

  // CreateValueFromData refuses an empty name.
  return bk_val_push(bk, bk->target.CreateValueFromData("val", data, entry->type));
}
