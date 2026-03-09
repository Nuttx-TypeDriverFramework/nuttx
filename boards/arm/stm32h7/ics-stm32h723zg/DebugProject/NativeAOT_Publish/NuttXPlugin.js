/*********************************************************************
*               SEGGER MICROCONTROLLER GmbH                          *
*       Solutions for real time microcontroller applications         *
**********************************************************************
*                                                                    *
*       (c) 1995 - 2018  SEGGER Microcontroller GmbH                 *
*                                                                    *
*       www.segger.com     Support: support@segger.com               *
*                                                                    *
**********************************************************************
*                                                                    *
*       Please note:                                                 *
*                                                                    *
*       Knowledge of this file may under no circumstances            *
*       be used to write a similar product                           *
*                                                                    *
*       Thank you for your fairness !                                *
*                                                                    *
**********************************************************************
*                                                                    *
*       Current version number will be inserted here                 *
*       when shipment is built.                                      *
*                                                                    *
**********************************************************************

----------------------------------------------------------------------
File    : NuttXPlugin.js
Purpose : Script for thread windows for NuttX
--------  END-OF-HEADER  ---------------------------------------------
*/

/*********************************************************************
*
*       Local Functions
*
**********************************************************************
*/

/*********************************************************************
*
*       AddList
*
* Function description
*   Adds all tasks of a task list to the task window
*
* Parameters
*   List:            task list (type xLIST)
*   CurrTaskAddr:    memory location of the executing task's control block (TCB)
*   sState:          common state of all tasks within 'list'
*/
function AddList(pList, sState) {
  var i;
  var context;
  var Item;
  var TaskAddr;
  var name;
  i = 0;
  while(pList) {
    Item    = Debug.evaluate("*(tcb_s*)" + pList);
    name    = Debug.evaluate("(char*)(*(tcb_s*)" + pList + ").name");
    context = Debug.evaluate("&(*(tcb_s*)" + pList + ").xcp");
    Threads.add(name, Item.lockcount, Item.sched_priority, sState, Item.adj_stack_size, Item.pid, Item.group, context);

    if (i > 1000) { // infinite loop guard
      break;
    }
    i++;
    pList = Item.flink;
  }
}

/*********************************************************************
*
*       API Functions
*
**********************************************************************
*/

/*********************************************************************
*
*       init
*
* Function description
*   Initializes the task window
*/
function init() {
  Threads.clear();
  Threads.newqueue("Task List");
  Threads.setColumns("Name", "Lock Count", "Priority", "Status", "Stack Info", "PID", "Task Group");
  Threads.setColor("Status", "ready", "executing", "blocked");
}

/*********************************************************************
*
*       update
*
* Function description
*   Updates the task window
*/
function update() {
  var i;
  var pList;
  var List;
  var MaxPriority;
  var CurrTaskAddr;
  var tasklists = new Array("g_readytorun", "g_pendingtasks", "g_waitingforsemaphore", "g_waitingforsignal");
  var taskstates = new Array("ready", "pending", "blocked (sema)", "blocked (signal)");

  Threads.clear();
 CurrTaskAddr = Debug.evaluate("g_running_tasks[0]");
  if(Debug.evaluate("g_running_tasks[0]") == 0) {
    return;
  }

  for (i = 0; i < tasklists.length; i++) {
    pList = Debug.evaluate(tasklists[i] + ".head");
    if (pList != 0) {
      AddList(pList, CurrTaskAddr,taskstates[i]);
    }
  }
}

/*********************************************************************
*
*       getregs
*
* Function description
*   Returns the register set of a task.
*   For ARM cores, this function is expected to return the values
*   of registers R0 to R15 and PSR.
*
* Parameters
*   hTask: integer number identifiying the task.
*   Identical to the last parameter supplied to method Threads.add.
*   For convenience, this should be the address of the TCB.
*
* Return Values
*   An array of unsigned integers containing the task’s register values.
*   The array must be sorted according to the logical indexes of the regs.
*   The logical register indexing scheme is defined by the ELF-DWARF ABI.
*
**********************************************************************
*/
function getregs(hTask) {
  var regs;
  var aRegs = new Array(17);
  if(hTask == undefined || hTask == null) {
    return undefined;
  }
  var context = Debug.evaluate("((tcb_s*)" + hTask + ")->xcp.regs");
  regs =context;
  args[0]=TargetInterface.peekWord(regs + i*28); //regs[28]; // R0
  args[1]=regs[29]; // R1
  args[2]=regs[30]; // R2
  args[3]=regs[31]; // R3
  args[4]=regs[2];  // R4
  args[5]=regs[3];  // R5
  args[6]=regs[4];  // R6
  args[7]=regs[5];  // R7
  args[8]=regs[6];  // R8
  args[9]=regs[7];  // R9
  args[10]=regs[8]; // R10
  args[11]=regs[9]; // R11
  args[12]=regs[32]; // R12
  args[13]=regs[0]; // R13 (SP)
  args[14]=regs[33]; // R14 (LR)
  args[15]=regs[34]; // R15 (PC)
  args[16]=regs[35]; // PSR
  return aRegs;
}

/*********************************************************************
*
*       getContextSwitchAddrs
*
*  Functions description
*    Returns an unsigned integer array containing the base addresses
*    of all functions that complete a task switch when executed.
*/
function getContextSwitchAddrs() {
  return [];
}

/*********************************************************************
*
*       getOSName()
*
*  Functions description:
*    Returns the name of the RTOS this script supplies support for
*/
function getOSName() {
  return "NuttX";
}

