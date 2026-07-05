#include "bk.h"

#include <lldb/API/LLDB.h>

#include <string>
#include <vector>

struct bk_local_t {
  std::string name;
  std::string type;
  std::string value;
};

struct bk_t {
  lldb::SBDebugger debugger;
  lldb::SBTarget target;
  lldb::SBProcess process;
  bk_state_t state;
  std::string stop_file;
  uint32_t stop_line;
  std::vector<bk_local_t> locals;
};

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

bool bk_launch(bk_t* bk, const char** argv) {
  if (!bk->target.IsValid()) return false;
  if (bk->state == BK_STATE_RUNNING || bk->state == BK_STATE_STOPPED) return false;

  bk->process = bk->target.LaunchSimple(argv, nullptr, nullptr);
  if (!bk->process.IsValid()) return false;
  bk->state = BK_STATE_RUNNING;
  return true;
}

void bk_kill(bk_t* bk) {
  if (bk->process.IsValid()) {
    bk->process.Kill();
    bk->process = lldb::SBProcess();
  }

  lldb::SBEvent event;
  lldb::SBListener listener = bk->debugger.GetListener();
  while (listener.GetNextEvent(event)) {}

  bk->state = bk->target.IsValid() ? BK_STATE_LOADED : BK_STATE_IDLE;
}

bool bk_next(bk_t* bk) {
  if (bk->state != BK_STATE_STOPPED) return false;

  lldb::SBThread thread = bk->process.GetSelectedThread();
  if (!thread.IsValid()) return false;
  thread.StepOver();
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

bk_state_t bk_state(bk_t* bk) {
  return bk->state;
}

static void bk_refresh_stop(bk_t* bk) {
  bk->stop_file.clear();
  bk->stop_line = 0;
  bk->locals.clear();

  lldb::SBThread thread = bk->process.GetSelectedThread();
  if (!thread.IsValid()) {
    thread = bk->process.GetThreadAtIndex(0);
  }
  if (!thread.IsValid()) return;

  lldb::SBFrame frame = thread.GetFrameAtIndex(0);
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
    lldb::SBValue value = values.GetValueAtIndex(it);
    if (!value.IsValid()) continue;

    const char* name = value.GetName();
    const char* type = value.GetDisplayTypeName();
    const char* scalar = value.GetValue();
    const char* summary = value.GetSummary();

    bk_local_t local;
    local.name = name ? name : "";
    local.type = type ? type : "";
    local.value = scalar ? scalar : (summary ? summary : "{...}");
    bk->locals.push_back(local);
  }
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

uint32_t bk_num_locals(bk_t* bk) {
  return (uint32_t)bk->locals.size();
}

bk_var_t bk_local(bk_t* bk, uint32_t index) {
  bk_var_t var = {};
  if (index >= bk->locals.size()) return var;
  bk_local_t& local = bk->locals[index];
  var.name = local.name.c_str();
  var.type = local.type.c_str();
  var.value = local.value.c_str();
  return var;
}
