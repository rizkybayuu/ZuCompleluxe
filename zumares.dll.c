// Ghidra 12.1.4 decompilation via REA / Ghidra Headless
// Source: zumares.dll   Total Functions: 159
// Program Base: 0x10000000
// Decompiled C source code.

// ========================================================
// EXPORTED SYMBOLS
// ========================================================
// Export/Global: IMAGE_DOS_HEADER_10000000 @ 0x10000000
// Export/Global: FUN_10001000 @ 0x10001000
// Export/Global: LAB_1000101a @ 0x1000101a
// Export/Global: FUN_10001020 @ 0x10001020
// Export/Global: LAB_1000104e @ 0x1000104e
// Export/Global: FUN_10001060 @ 0x10001060
// Export/Global: LAB_10001071 @ 0x10001071
// Export/Global: FUN_10001080 @ 0x10001080
// Export/Global: LAB_10001093 @ 0x10001093
// Export/Global: LAB_100010bd @ 0x100010bd
// Export/Global: LAB_100010c3 @ 0x100010c3
// Export/Global: LAB_100010cc @ 0x100010cc
// Export/Global: FUN_100010e0 @ 0x100010e0
// Export/Global: LAB_100010f5 @ 0x100010f5
// Export/Global: LAB_10001100 @ 0x10001100
// Export/Global: LAB_10001119 @ 0x10001119
// Export/Global: FUN_10001130 @ 0x10001130
// Export/Global: LAB_10001152 @ 0x10001152
// Export/Global: LAB_1000115a @ 0x1000115a
// Export/Global: LAB_1000115d @ 0x1000115d
// Export/Global: LAB_10001165 @ 0x10001165
// Export/Global: LAB_10001180 @ 0x10001180
// Export/Global: LAB_10001190 @ 0x10001190
// Export/Global: FUN_100011a0 @ 0x100011a0
// Export/Global: LAB_100011b0 @ 0x100011b0
// Export/Global: LAB_100011bc @ 0x100011bc
// Export/Global: LAB_100011c2 @ 0x100011c2
// Export/Global: LAB_100011cf @ 0x100011cf
// Export/Global: LAB_100011d7 @ 0x100011d7
// Export/Global: LAB_100011df @ 0x100011df
// Export/Global: LAB_100011e0 @ 0x100011e0
// Export/Global: LAB_100011e6 @ 0x100011e6
// Export/Global: FUN_100011f0 @ 0x100011f0
// Export/Global: LAB_10001225 @ 0x10001225
// Export/Global: LAB_10001270 @ 0x10001270
// Export/Global: FUN_10001280 @ 0x10001280
// Export/Global: LAB_10001300 @ 0x10001300
// Export/Global: LAB_1000130f @ 0x1000130f
// Export/Global: LAB_10001315 @ 0x10001315
// Export/Global: LAB_1000131a @ 0x1000131a
// Export/Global: LAB_10001353 @ 0x10001353
// Export/Global: LAB_10001387 @ 0x10001387
// Export/Global: LAB_1000138c @ 0x1000138c
// Export/Global: LAB_1000139f @ 0x1000139f
// Export/Global: LAB_1000141f @ 0x1000141f
// Export/Global: LAB_10001453 @ 0x10001453
// Export/Global: LAB_1000145e @ 0x1000145e
// Export/Global: FUN_10001470 @ 0x10001470
// Export/Global: LAB_100014b4 @ 0x100014b4
// Export/Global: LAB_100014d2 @ 0x100014d2
// Export/Global: LAB_100014dc @ 0x100014dc
// Export/Global: LAB_100014df @ 0x100014df
// Export/Global: LAB_100014e9 @ 0x100014e9
// Export/Global: FUN_100014f0 @ 0x100014f0
// Export/Global: LAB_10001545 @ 0x10001545
// Export/Global: FUN_10001590 @ 0x10001590
// Export/Global: LAB_100015de @ 0x100015de
// Export/Global: LAB_100015e5 @ 0x100015e5
// Export/Global: FUN_100015f0 @ 0x100015f0
// Export/Global: FUN_10001640 @ 0x10001640
// Export/Global: LAB_100016b9 @ 0x100016b9
// Export/Global: LAB_10001736 @ 0x10001736
// Export/Global: LAB_1000175c @ 0x1000175c
// Export/Global: FUN_10001770 @ 0x10001770
// Export/Global: LAB_100017a8 @ 0x100017a8
// Export/Global: LAB_100017e4 @ 0x100017e4
// Export/Global: LAB_100017f6 @ 0x100017f6
// Export/Global: LAB_100017fb @ 0x100017fb
// Export/Global: LAB_10001806 @ 0x10001806
// Export/Global: FUN_10001810 @ 0x10001810
// Export/Global: LAB_1000187f @ 0x1000187f
// Export/Global: LAB_100018c4 @ 0x100018c4
// Export/Global: LAB_10001944 @ 0x10001944
// Export/Global: LAB_1000194d @ 0x1000194d
// Export/Global: Ordinal_9 @ 0x10001980
// Export/Global: isTrial @ 0x10001980
// Export/Global: FUN_10001990 @ 0x10001990
// Export/Global: LAB_100019c0 @ 0x100019c0
// Export/Global: LAB_100019f0 @ 0x100019f0
// Export/Global: LAB_100019fb @ 0x100019fb
// Export/Global: LAB_10001a00 @ 0x10001a00
// Export/Global: LAB_10001a15 @ 0x10001a15
// Export/Global: LAB_10001a1e @ 0x10001a1e
// Export/Global: LAB_10001a22 @ 0x10001a22
// Export/Global: LAB_10001a28 @ 0x10001a28
// Export/Global: LAB_10001a31 @ 0x10001a31
// Export/Global: LAB_10001a32 @ 0x10001a32
// Export/Global: LAB_10001a3b @ 0x10001a3b
// Export/Global: Ordinal_1 @ 0x10001a40
// Export/Global: DecrementTrial @ 0x10001a40
// Export/Global: LAB_10001a69 @ 0x10001a69
// Export/Global: LAB_10001a70 @ 0x10001a70
// Export/Global: LAB_10001a75 @ 0x10001a75
// Export/Global: LAB_10001afe @ 0x10001afe
// Export/Global: LAB_10001b07 @ 0x10001b07
// Export/Global: Ordinal_4 @ 0x10001b20
// Export/Global: GetLicensee @ 0x10001b20
// Export/Global: LAB_10001b31 @ 0x10001b31
// Export/Global: Ordinal_7 @ 0x10001b50
// Export/Global: TrialsRemaining @ 0x10001b50
// Export/Global: Ordinal_8 @ 0x10001b60
// Export/Global: getTrialString @ 0x10001b60
// Export/Global: LAB_10001b9f @ 0x10001b9f
// Export/Global: LAB_10001bdb @ 0x10001bdb
// Export/Global: LAB_10001bf9 @ 0x10001bf9
// Export/Global: LAB_10001c0c @ 0x10001c0c
// Export/Global: LAB_10001c18 @ 0x10001c18
// Export/Global: FUN_10001c40 @ 0x10001c40
// Export/Global: LAB_10001c62 @ 0x10001c62
// Export/Global: FUN_10001c70 @ 0x10001c70
// Export/Global: LAB_10001c98 @ 0x10001c98
// Export/Global: LAB_10001cb0 @ 0x10001cb0
// Export/Global: LAB_10001d40 @ 0x10001d40
// Export/Global: LAB_10001d48 @ 0x10001d48
// Export/Global: LAB_10001d50 @ 0x10001d50
// Export/Global: LAB_10001d6c @ 0x10001d6c
// Export/Global: LAB_10001d73 @ 0x10001d73
// Export/Global: LAB_10001d87 @ 0x10001d87
// Export/Global: LAB_10001d97 @ 0x10001d97
// Export/Global: LAB_10001da0 @ 0x10001da0
// Export/Global: FUN_10001db0 @ 0x10001db0
// Export/Global: LAB_10001dc7 @ 0x10001dc7
// Export/Global: LAB_10001de6 @ 0x10001de6
// Export/Global: LAB_10001df8 @ 0x10001df8
// Export/Global: LAB_10001dfd @ 0x10001dfd
// Export/Global: LAB_10001e05 @ 0x10001e05
// Export/Global: LAB_10001e21 @ 0x10001e21
// Export/Global: LAB_10001e5c @ 0x10001e5c
// Export/Global: LAB_10001e78 @ 0x10001e78
// Export/Global: LAB_10001e82 @ 0x10001e82
// Export/Global: LAB_10001e90 @ 0x10001e90
// Export/Global: LAB_10001e9a @ 0x10001e9a
// Export/Global: LAB_10001ee0 @ 0x10001ee0
// Export/Global: LAB_10001ef5 @ 0x10001ef5
// Export/Global: LAB_10001f00 @ 0x10001f00
// Export/Global: LAB_10001f0b @ 0x10001f0b
// Export/Global: LAB_10001f30 @ 0x10001f30
// Export/Global: LAB_10001f37 @ 0x10001f37
// Export/Global: LAB_10001f3a @ 0x10001f3a
// Export/Global: FUN_10001f50 @ 0x10001f50
// Export/Global: LAB_10001fc6 @ 0x10001fc6
// Export/Global: LAB_10001fcd @ 0x10001fcd
// Export/Global: LAB_10001fd2 @ 0x10001fd2
// Export/Global: LAB_10002010 @ 0x10002010
// Export/Global: LAB_1000207f @ 0x1000207f
// Export/Global: LAB_10002101 @ 0x10002101
// Export/Global: LAB_1000212a @ 0x1000212a
// Export/Global: LAB_1000212c @ 0x1000212c
// Export/Global: FUN_10002140 @ 0x10002140
// Export/Global: LAB_100021b3 @ 0x100021b3
// Export/Global: LAB_100021bd @ 0x100021bd
// Export/Global: FUN_100021f0 @ 0x100021f0
// Export/Global: Ordinal_5 @ 0x10002270
// Export/Global: GetPurchaseURL @ 0x10002270
// Export/Global: LAB_100022d5 @ 0x100022d5
// Export/Global: LAB_10002304 @ 0x10002304
// Export/Global: LAB_10002337 @ 0x10002337
// Export/Global: LAB_1000233e @ 0x1000233e
// Export/Global: LAB_1000234e @ 0x1000234e
// Export/Global: FUN_10002360 @ 0x10002360
// Export/Global: LAB_10002385 @ 0x10002385
// Export/Global: FUN_100023a0 @ 0x100023a0
// Export/Global: LAB_100023cb @ 0x100023cb
// Export/Global: LAB_1000241c @ 0x1000241c
// Export/Global: LAB_1000247b @ 0x1000247b
// Export/Global: LAB_1000247d @ 0x1000247d
// Export/Global: LAB_1000250b @ 0x1000250b
// Export/Global: LAB_10002558 @ 0x10002558
// Export/Global: LAB_100025ce @ 0x100025ce
// Export/Global: LAB_1000262e @ 0x1000262e
// Export/Global: LAB_10002653 @ 0x10002653
// Export/Global: LAB_1000267b @ 0x1000267b
// Export/Global: LAB_10002719 @ 0x10002719
// Export/Global: LAB_1000273d @ 0x1000273d
// Export/Global: LAB_100027b1 @ 0x100027b1
// Export/Global: LAB_100027cb @ 0x100027cb
// Export/Global: LAB_100027fc @ 0x100027fc
// Export/Global: LAB_100028c2 @ 0x100028c2
// Export/Global: LAB_100028e0 @ 0x100028e0
// Export/Global: LAB_10002918 @ 0x10002918
// Export/Global: FUN_10002a50 @ 0x10002a50
// Export/Global: LAB_10002ad4 @ 0x10002ad4
// Export/Global: LAB_10002ae3 @ 0x10002ae3
// Export/Global: FUN_10002af0 @ 0x10002af0
// Export/Global: LAB_10002b36 @ 0x10002b36
// Export/Global: LAB_10002b74 @ 0x10002b74
// Export/Global: LAB_10002ba6 @ 0x10002ba6
// Export/Global: LAB_10002be2 @ 0x10002be2
// Export/Global: FUN_10002bf0 @ 0x10002bf0
// Export/Global: LAB_10002ca6 @ 0x10002ca6
// Export/Global: LAB_10002cd8 @ 0x10002cd8
// Export/Global: LAB_10002cee @ 0x10002cee
// Export/Global: LAB_10002d01 @ 0x10002d01
// Export/Global: LAB_10002d30 @ 0x10002d30
// Export/Global: LAB_10002d42 @ 0x10002d42
// Export/Global: FUN_10002d50 @ 0x10002d50
// Export/Global: LAB_10002e33 @ 0x10002e33
// Export/Global: LAB_10002ebc @ 0x10002ebc
// Export/Global: LAB_10002ebd @ 0x10002ebd
// Export/Global: FUN_10002ed0 @ 0x10002ed0
// Export/Global: FUN_10002ee0 @ 0x10002ee0
// Export/Global: entry @ 0x10002f00
// Export/Global: LAB_10002f28 @ 0x10002f28
// Export/Global: LAB_10002f36 @ 0x10002f36
// Export/Global: FUN_10002f40 @ 0x10002f40
// Export/Global: LAB_10002f88 @ 0x10002f88
// Export/Global: FUN_10002fa0 @ 0x10002fa0
// Export/Global: LAB_10002fb0 @ 0x10002fb0
// Export/Global: LAB_10003020 @ 0x10003020
// Export/Global: LAB_10003030 @ 0x10003030
// Export/Global: LAB_10003070 @ 0x10003070
// Export/Global: LAB_1000309c @ 0x1000309c
// Export/Global: LAB_100030c6 @ 0x100030c6
// Export/Global: LAB_100030ce @ 0x100030ce
// Export/Global: LAB_100030e0 @ 0x100030e0
// Export/Global: LAB_100030f6 @ 0x100030f6
// Export/Global: FUN_10003120 @ 0x10003120
// Export/Global: LAB_10003130 @ 0x10003130
// Export/Global: LAB_100031a5 @ 0x100031a5
// Export/Global: LAB_100031b5 @ 0x100031b5
// Export/Global: LAB_100031f0 @ 0x100031f0
// Export/Global: LAB_1000321c @ 0x1000321c
// Export/Global: LAB_10003246 @ 0x10003246
// Export/Global: LAB_1000324e @ 0x1000324e
// Export/Global: LAB_10003260 @ 0x10003260
// Export/Global: LAB_10003276 @ 0x10003276
// Export/Global: FUN_100032a0 @ 0x100032a0
// Export/Global: LAB_100032b0 @ 0x100032b0
// Export/Global: LAB_100032bb @ 0x100032bb
// Export/Global: LAB_100032c3 @ 0x100032c3
// Export/Global: FUN_100032d0 @ 0x100032d0
// Export/Global: LAB_10003313 @ 0x10003313
// Export/Global: FUN_10003320 @ 0x10003320
// Export/Global: Ordinal_2 @ 0x10003350
// Export/Global: _DoExitPopup@16 @ 0x10003350
// Export/Global: LAB_10003421 @ 0x10003421
// Export/Global: LAB_1000343a @ 0x1000343a
// Export/Global: LAB_10003446 @ 0x10003446
// Export/Global: LAB_10003452 @ 0x10003452
// Export/Global: LAB_1000346d @ 0x1000346d
// Export/Global: LAB_10003485 @ 0x10003485
// Export/Global: Ordinal_3 @ 0x10003490
// Export/Global: DoMessage @ 0x10003490
// Export/Global: LAB_100034d0 @ 0x100034d0
// Export/Global: LAB_10003523 @ 0x10003523
// Export/Global: LAB_1000353c @ 0x1000353c
// Export/Global: LAB_10003551 @ 0x10003551
// Export/Global: LAB_1000356a @ 0x1000356a
// Export/Global: LAB_10003580 @ 0x10003580
// Export/Global: LAB_10003585 @ 0x10003585
// Export/Global: LAB_10003591 @ 0x10003591
// Export/Global: LAB_100035b1 @ 0x100035b1
// Export/Global: LAB_100035fc @ 0x100035fc
// Export/Global: LAB_1000360a @ 0x1000360a
// Export/Global: LAB_1000361b @ 0x1000361b
// Export/Global: LAB_10003626 @ 0x10003626
// Export/Global: LAB_1000363f @ 0x1000363f
// Export/Global: LAB_10003647 @ 0x10003647
// Export/Global: Ordinal_6 @ 0x10003660
// Export/Global: PauseTrialCountdown @ 0x10003660
// Export/Global: FUN_10003670 @ 0x10003670
// Export/Global: FUN_10003680 @ 0x10003680
// Export/Global: FUN_100036b0 @ 0x100036b0
// Export/Global: LAB_10003757 @ 0x10003757
// Export/Global: FUN_100037f0 @ 0x100037f0
// Export/Global: FUN_10003800 @ 0x10003800
// Export/Global: FUN_10003810 @ 0x10003810
// Export/Global: FUN_10003820 @ 0x10003820
// Export/Global: FUN_100038b0 @ 0x100038b0
// Export/Global: FUN_100038d0 @ 0x100038d0
// Export/Global: LAB_10003965 @ 0x10003965
// Export/Global: LAB_10003993 @ 0x10003993
// Export/Global: LAB_100039a0 @ 0x100039a0
// Export/Global: LAB_100039a1 @ 0x100039a1
// Export/Global: LAB_100039b0 @ 0x100039b0
// Export/Global: LAB_100039d1 @ 0x100039d1
// Export/Global: LAB_100039d8 @ 0x100039d8
// Export/Global: FUN_100039f0 @ 0x100039f0
// Export/Global: LAB_10003a0b @ 0x10003a0b
// Export/Global: LAB_10003a1c @ 0x10003a1c
// Export/Global: LAB_10003a2d @ 0x10003a2d
// Export/Global: LAB_10003a30 @ 0x10003a30
// Export/Global: LAB_10003a57 @ 0x10003a57
// Export/Global: LAB_10003a5d @ 0x10003a5d
// Export/Global: LAB_10003a70 @ 0x10003a70
// Export/Global: LAB_10003a86 @ 0x10003a86
// Export/Global: LAB_10003a90 @ 0x10003a90
// Export/Global: LAB_10003a9d @ 0x10003a9d
// Export/Global: LAB_10003abb @ 0x10003abb
// Export/Global: FUN_10003ad0 @ 0x10003ad0
// Export/Global: FUN_10003b00 @ 0x10003b00
// Export/Global: LAB_10003b22 @ 0x10003b22
// Export/Global: FUN_10003b30 @ 0x10003b30
// Export/Global: LAB_10003b51 @ 0x10003b51
// Export/Global: LAB_10003b53 @ 0x10003b53
// Export/Global: LAB_10003b8b @ 0x10003b8b
// Export/Global: LAB_10003b97 @ 0x10003b97
// Export/Global: FUN_10003ba0 @ 0x10003ba0
// Export/Global: LAB_10003bbc @ 0x10003bbc
// Export/Global: FUN_10003bc0 @ 0x10003bc0
// Export/Global: FUN_10003bf0 @ 0x10003bf0
// Export/Global: LAB_10003c12 @ 0x10003c12
// Export/Global: __alldiv @ 0x10003c20
// Export/Global: LAB_10003c41 @ 0x10003c41
// Export/Global: LAB_10003c5d @ 0x10003c5d
// Export/Global: LAB_10003c79 @ 0x10003c79
// Export/Global: LAB_10003c87 @ 0x10003c87
// Export/Global: LAB_10003cb5 @ 0x10003cb5
// Export/Global: LAB_10003cb6 @ 0x10003cb6
// Export/Global: LAB_10003cba @ 0x10003cba
// Export/Global: LAB_10003cc4 @ 0x10003cc4
// Export/Global: __chkstk @ 0x10003cd0
// Export/Global: LAB_10003ce5 @ 0x10003ce5
// Export/Global: LAB_10003cea @ 0x10003cea
// Export/Global: PTR_RegCreateKeyA_10004000 @ 0x10004000
// Export/Global: PTR_RegQueryValueExA_10004004 @ 0x10004004
// Export/Global: PTR_RegOpenKeyExA_10004008 @ 0x10004008
// Export/Global: PTR_RegCloseKey_1000400c @ 0x1000400c
// Export/Global: PTR_RegSetValueExA_10004010 @ 0x10004010
// Export/Global: PTR_FindFirstFileA_10004018 @ 0x10004018
// Export/Global: PTR_FindClose_1000401c @ 0x1000401c
// Export/Global: PTR_Sleep_10004020 @ 0x10004020
// Export/Global: PTR_InterlockedIncrement_10004024 @ 0x10004024
// Export/Global: PTR_CreateThread_10004028 @ 0x10004028
// Export/Global: PTR_ReadFile_1000402c @ 0x1000402c
// Export/Global: PTR_InterlockedDecrement_10004030 @ 0x10004030
// Export/Global: PTR_lstrlenA_10004034 @ 0x10004034
// Export/Global: PTR_lstrcpyA_10004038 @ 0x10004038
// Export/Global: PTR_GetSystemInfo_1000403c @ 0x1000403c
// Export/Global: PTR_GetProfileIntA_10004040 @ 0x10004040
// Export/Global: PTR_WriteProfileStringA_10004044 @ 0x10004044
// Export/Global: PTR_GetSystemTimeAsFileTime_10004048 @ 0x10004048
// Export/Global: PTR_lstrcmpA_1000404c @ 0x1000404c
// Export/Global: PTR_lstrcpynA_10004050 @ 0x10004050
// Export/Global: PTR_lstrcatA_10004054 @ 0x10004054
// Export/Global: PTR_lstrcmpiA_10004058 @ 0x10004058
// Export/Global: PTR_GetTickCount_1000405c @ 0x1000405c
// Export/Global: PTR_GetModuleHandleA_10004060 @ 0x10004060
// Export/Global: PTR_GlobalUnlock_10004064 @ 0x10004064
// Export/Global: PTR_GlobalLock_10004068 @ 0x10004068
// Export/Global: PTR_GlobalAlloc_1000406c @ 0x1000406c
// Export/Global: PTR_CreateProcessA_10004070 @ 0x10004070
// Export/Global: PTR_GetModuleFileNameA_10004074 @ 0x10004074
// Export/Global: PTR_CloseHandle_10004078 @ 0x10004078
// Export/Global: PTR_GetLastError_1000407c @ 0x1000407c
// Export/Global: PTR_WriteFile_10004080 @ 0x10004080
// Export/Global: PTR_CreateFileA_10004084 @ 0x10004084
// Export/Global: PTR_GetTempFileNameA_10004088 @ 0x10004088
// Export/Global: PTR_GetTempPathA_1000408c @ 0x1000408c
// Export/Global: PTR_LocalFree_10004090 @ 0x10004090
// Export/Global: PTR_LocalLock_10004094 @ 0x10004094
// Export/Global: PTR_LocalAlloc_10004098 @ 0x10004098
// Export/Global: PTR_ExitProcess_1000409c @ 0x1000409c
// Export/Global: PTR_ExitThread_100040a0 @ 0x100040a0
// Export/Global: PTR_GetCurrentProcessId_100040a4 @ 0x100040a4
// Export/Global: PTR_DeleteFileA_100040a8 @ 0x100040a8
// Export/Global: PTR_ExtractIconA_100040b0 @ 0x100040b0
// Export/Global: PTR_ShellExecuteA_100040b4 @ 0x100040b4
// Export/Global: PTR_GetDlgItemTextA_100040bc @ 0x100040bc
// Export/Global: PTR_GetForegroundWindow_100040c0 @ 0x100040c0
// Export/Global: PTR_EnumWindows_100040c4 @ 0x100040c4
// Export/Global: PTR_SetForegroundWindow_100040c8 @ 0x100040c8
// Export/Global: PTR_GetKeyboardType_100040cc @ 0x100040cc
// Export/Global: PTR_wsprintfA_100040d0 @ 0x100040d0
// Export/Global: PTR_LoadStringA_100040d4 @ 0x100040d4
// Export/Global: PTR_DestroyWindow_100040d8 @ 0x100040d8
// Export/Global: PTR_EndDialog_100040dc @ 0x100040dc
// Export/Global: PTR_GetWindowLongA_100040e0 @ 0x100040e0
// Export/Global: PTR_SetWindowTextA_100040e4 @ 0x100040e4
// Export/Global: PTR_GetWindowTextA_100040e8 @ 0x100040e8
// Export/Global: PTR_SetWindowPos_100040ec @ 0x100040ec
// Export/Global: PTR_GetWindowRect_100040f0 @ 0x100040f0
// Export/Global: PTR_SystemParametersInfoA_100040f4 @ 0x100040f4
// Export/Global: PTR_SetDlgItemTextA_100040f8 @ 0x100040f8
// Export/Global: PTR_SetWindowLongA_100040fc @ 0x100040fc
// Export/Global: PTR_CloseClipboard_10004100 @ 0x10004100
// Export/Global: PTR_SetClipboardData_10004104 @ 0x10004104
// Export/Global: PTR_EmptyClipboard_10004108 @ 0x10004108
// Export/Global: PTR_OpenClipboard_1000410c @ 0x1000410c
// Export/Global: PTR_MessageBoxA_10004110 @ 0x10004110
// Export/Global: PTR_MessageBeep_10004114 @ 0x10004114
// Export/Global: PTR_SendMessageA_10004118 @ 0x10004118
// Export/Global: PTR_EnableWindow_1000411c @ 0x1000411c
// Export/Global: PTR_IsWindowEnabled_10004120 @ 0x10004120
// Export/Global: PTR_GetDlgItem_10004124 @ 0x10004124
// Export/Global: PTR_IsIconic_10004128 @ 0x10004128
// Export/Global: PTR_DialogBoxParamA_1000412c @ 0x1000412c
// Export/Global: PTR_IsWindow_10004130 @ 0x10004130
// Export/Global: PTR_DispatchMessageA_10004134 @ 0x10004134
// Export/Global: PTR_TranslateMessage_10004138 @ 0x10004138
// Export/Global: PTR_IsChild_1000413c @ 0x1000413c
// Export/Global: PTR_IsDialogMessageA_10004140 @ 0x10004140
// Export/Global: PTR_GetMessageA_10004144 @ 0x10004144
// Export/Global: PTR_ShowWindow_10004148 @ 0x10004148
// Export/Global: PTR_CreateDialogParamA_1000414c @ 0x1000414c
// Export/Global: PTR_GetWindowThreadProcessId_10004150 @ 0x10004150
// Export/Global: PTR_IsWindowVisible_10004154 @ 0x10004154
// Export/Global: PTR_PostMessageA_10004158 @ 0x10004158
// Export/Global: PTR_InternetSetFilePointer_10004160 @ 0x10004160
// Export/Global: PTR_InternetReadFile_10004164 @ 0x10004164
// Export/Global: PTR_InternetOpenA_10004168 @ 0x10004168
// Export/Global: PTR_InternetConnectA_1000416c @ 0x1000416c
// Export/Global: PTR_HttpOpenRequestA_10004170 @ 0x10004170
// Export/Global: PTR_HttpSendRequestA_10004174 @ 0x10004174
// Export/Global: PTR_HttpQueryInfoA_10004178 @ 0x10004178
// Export/Global: PTR_InternetCloseHandle_1000417c @ 0x1000417c
// Export/Global: PTR_InternetCrackUrlA_10004180 @ 0x10004180
// Export/Global: PTR_InternetGetConnectedState_10004184 @ 0x10004184
// Export/Global: s_CHONGCHINGBAK_10004190 @ 0x10004190
// Export/Global: s_HONGCHINGBAK_10004190+1 @ 0x10004191
// Export/Global: s_ONGCHINGBAK_10004190+2 @ 0x10004192
// Export/Global: s_NGCHINGBAK_10004190+3 @ 0x10004193
// Export/Global: s_GCHINGBAK_10004190+4 @ 0x10004194
// Export/Global: s_TRIAL_10004204 @ 0x10004204
// Export/Global: s_PRODUCT_1000420c @ 0x1000420c
// Export/Global: s_GSZLINK_10004214 @ 0x10004214
// Export/Global: s_Software\GameHouse\_1000421c @ 0x1000421c
// Export/Global: s_iexplore.exe_10004230 @ 0x10004230
// Export/Global: s_ONEXIT_10004240 @ 0x10004240
// Export/Global: DAT_10004247 @ 0x10004247
// Export/Global: s_RegName_10004248 @ 0x10004248
// Export/Global: s_RegFault_10004250 @ 0x10004250
// Export/Global: s_Registration_1000425c @ 0x1000425c
// Export/Global: s_ne%si.dll-%s-%s-%x_1000426c @ 0x1000426c
// Export/Global: s_ne%si.dll-%s-%x_10004280 @ 0x10004280
// Export/Global: DAT_10004290 @ 0x10004290
// Export/Global: s_ne%sc%c_10004294 @ 0x10004294
// Export/Global: DAT_1000429c @ 0x1000429c
// Export/Global: DAT_100042a0 @ 0x100042a0
// Export/Global: s_FirstDay_100042a4 @ 0x100042a4
// Export/Global: DAT_100042b0 @ 0x100042b0
// Export/Global: DAT_100042b4 @ 0x100042b4
// Export/Global: s_HACKER_100042b8 @ 0x100042b8
// Export/Global: s_http://store.gamehouse.com/check_100042c0 @ 0x100042c0
// Export/Global: DAT_100042f0 @ 0x100042f0
// Export/Global: s_%AFFIL%_100042f8 @ 0x100042f8
// Export/Global: s_%DAYS%_10004300 @ 0x10004300
// Export/Global: s_%MINUTES%_10004308 @ 0x10004308
// Export/Global: DAT_10004314 @ 0x10004314
// Export/Global: DAT_10004318 @ 0x10004318
// Export/Global: DAT_10004320 @ 0x10004320
// Export/Global: s_https:_10004328 @ 0x10004328
// Export/Global: s_http:_10004330 @ 0x10004330
// Export/Global: DAT_10004338 @ 0x10004338
// Export/Global: DAT_1000433c @ 0x1000433c
// Export/Global: s_rundll32.exe_"%s",_DoExitPopup@1_10004340 @ 0x10004340
// Export/Global: s_0x%08x_10004368 @ 0x10004368
// Export/Global: DAT_10004370 @ 0x10004370
// Export/Global: PTR_LAB_10004374 @ 0x10004374
// Export/Global: DAT_10004388 @ 0x10004388
// Export/Global: DAT_1000438c @ 0x1000438c
// Export/Global: s_GAMEHOUSE.NET.URL_10004390 @ 0x10004390
// Export/Global: DWORD_100043a4 @ 0x100043a4
// Export/Global: IMAGE_DIRECTORY_ENTRY_EXPORT_10004c20 @ 0x10004c20
// Export/Global: DAT_10004c48 @ 0x10004c48
// Export/Global: DAT_10004c6c @ 0x10004c6c
// Export/Global: WORD_10004c90 @ 0x10004c90
// Export/Global: s_lockdll.dll_10004ca2 @ 0x10004ca2
// Export/Global: s_DecrementTrial_10004cae @ 0x10004cae
// Export/Global: s__DoExitPopup@16_10004cbd @ 0x10004cbd
// Export/Global: s_DoMessage_10004ccd @ 0x10004ccd
// Export/Global: s_GetLicensee_10004cd7 @ 0x10004cd7
// Export/Global: s_GetPurchaseURL_10004ce3 @ 0x10004ce3
// Export/Global: s_PauseTrialCountdown_10004cf2 @ 0x10004cf2
// Export/Global: s_TrialsRemaining_10004d06 @ 0x10004d06
// Export/Global: s_getTrialString_10004d16 @ 0x10004d16
// Export/Global: s_isTrial_10004d25 @ 0x10004d25
// Export/Global: DAT_10005000 @ 0x10005000
// Export/Global: DAT_10005004 @ 0x10005004
// Export/Global: DAT_10005008 @ 0x10005008
// Export/Global: PTR_s_Software\GameHouse\_1000500c @ 0x1000500c
// Export/Global: PTR_s_GSZLINK_10005010 @ 0x10005010
// Export/Global: PTR_s_PRODUCT_10005014 @ 0x10005014
// Export/Global: PTR_s_TRIAL_10005018 @ 0x10005018
// Export/Global: PTR_s_CHONGCHINGBAK_1000501c @ 0x1000501c
// Export/Global: DAT_10005020 @ 0x10005020
// Export/Global: DAT_10005024 @ 0x10005024
// Export/Global: DAT_10005028 @ 0x10005028
// Export/Global: s_ZXHYGKLQ9867WEPRCDSANMJBVFTU5342_10005030 @ 0x10005030
// Export/Global: DAT_10005060 @ 0x10005060
// Export/Global: DAT_10005064 @ 0x10005064
// Export/Global: DAT_10005068 @ 0x10005068
// Export/Global: DAT_1000506c @ 0x1000506c
// Export/Global: DAT_10005070 @ 0x10005070
// Export/Global: DAT_10005078 @ 0x10005078
// Export/Global: DAT_10005178 @ 0x10005178
// Export/Global: DAT_10005179 @ 0x10005179
// Export/Global: DAT_1000517a @ 0x1000517a
// Export/Global: DAT_1000517b @ 0x1000517b
// Export/Global: DAT_10005280 @ 0x10005280
// Export/Global: DAT_10005281 @ 0x10005281
// Export/Global: DAT_10005282 @ 0x10005282
// Export/Global: DAT_10005680 @ 0x10005680
// Export/Global: DAT_10005681 @ 0x10005681
// Export/Global: DAT_10005a80 @ 0x10005a80
// Export/Global: DAT_10005a84 @ 0x10005a84
// Export/Global: DAT_10005ad0 @ 0x10005ad0
// Export/Global: DAT_10005ad4 @ 0x10005ad4
// Export/Global: DAT_10005adc @ 0x10005adc
// Export/Global: DAT_10005ae0 @ 0x10005ae0
// Export/Global: DAT_10005ae4 @ 0x10005ae4
// Export/Global: DAT_10005ae8 @ 0x10005ae8
// Export/Global: DAT_10006000 @ 0x10006000
// Export/Global: DAT_10006001 @ 0x10006001
// Export/Global: s_21happyday_10006002 @ 0x10006002
// Export/Global: IMAGE_RESOURCE_DIRECTORY_10007000 @ 0x10007000
// Export/Global: Rsrc_Dialog_cd_409 @ 0x10007130
// Export/Global: Rsrc_Dialog_cf_409 @ 0x10007470
// Export/Global: Rsrc_Dialog_ce_409 @ 0x10007648
// Export/Global: Rsrc_StringTable_1_409 @ 0x10007a80
// Export/Global: pu_Sorry,_no_more_trial_sessions_al_10007aae @ 0x10007aae
// Export/Global: pu_You_have_%d_sessions_remaining._10007bc8 @ 0x10007bc8
// Export/Global: pu_Click_the_'Buy_Now!'_button_to_p_10007c08 @ 0x10007c08
// Export/Global: pu_The_registration_information_you_10007cbc @ 0x10007cbc
// Export/Global: pu_The_license_code_you_entered_is_n_10007ed6 @ 0x10007ed6
// Export/Global: pu_Thank_you_for_playing_this_game._10007fbe @ 0x10007fbe
// Export/Global: Rsrc_StringTable_2_409 @ 0x10008038
// Export/Global: pu_You_may_also_play_this_game_in_t_1000803a @ 0x1000803a
// Export/Global: pu_You_must_have_administrative_pri_100080e2 @ 0x100080e2
// Export/Global: pu_Sorry,_trial_time_has_expired_fo_100081de @ 0x100081de
// Export/Global: pu_You_have_%d_minutes_remaining._1000822a @ 0x1000822a
// Export/Global: pu_Cancel_10008268 @ 0x10008268
// Export/Global: pu_This_session_will_only_last_%d_m_10008276 @ 0x10008276
// Export/Global: IMAGE_BASE_RELOCATION_10009000 @ 0x10009000
// Export/Global: ExceptionList @ 0xffdff000
// Export/Global: StackBase @ 0xffdff004
// Export/Global: StackLimit @ 0xffdff008
// Export/Global: SubSystemTib @ 0xffdff00c
// Export/Global: FiberData @ 0xffdff010
// Export/Global: ArbitraryUserPointer @ 0xffdff014
// Export/Global: Self @ 0xffdff018
// Export/Global: EnvironmentPointer @ 0xffdff01c
// Export/Global: ClientId @ 0xffdff020
// Export/Global: ActiveRpcHandle @ 0xffdff028
// Export/Global: ThreadLocalStoragePointer @ 0xffdff02c
// Export/Global: ProcessEnvironmentBlock @ 0xffdff030
// Export/Global: LastErrorValue @ 0xffdff034
// Export/Global: CountOfOwnedCriticalSections @ 0xffdff038
// Export/Global: CsrClientThread @ 0xffdff03c
// Export/Global: Win32ThreadInfo @ 0xffdff040
// Export/Global: User32Reserved @ 0xffdff044
// Export/Global: UserReserved @ 0xffdff0ac
// Export/Global: WOW32Reserved @ 0xffdff0c0
// Export/Global: CurrentLocale @ 0xffdff0c4
// Export/Global: FpSoftwareStatusRegister @ 0xffdff0c8
// Export/Global: SystemReserved1 @ 0xffdff0cc
// Export/Global: ExceptionCode @ 0xffdff1a4
// Export/Global: ActivationContextStackPointer @ 0xffdff1a8
// Export/Global: SpareBytes @ 0xffdff1ac
// Export/Global: TxFsContext @ 0xffdff1d0
// Export/Global: GdiTebBatch @ 0xffdff1d4
// Export/Global: RealClientId @ 0xffdff6b4
// Export/Global: GdiCachedProcessHandle @ 0xffdff6bc
// Export/Global: GdiClientPID @ 0xffdff6c0
// Export/Global: GdiCLientTID @ 0xffdff6c4
// Export/Global: GdiThreadLocalInfo @ 0xffdff6c8
// Export/Global: Win32ClientInfo @ 0xffdff6cc
// Export/Global: glDispatchTable @ 0xffdff7c4
// Export/Global: glReserved1 @ 0xffdffb68
// Export/Global: glReserved2 @ 0xffdffbdc
// Export/Global: glSectionInfo @ 0xffdffbe0
// Export/Global: glSection @ 0xffdffbe4
// Export/Global: glTable @ 0xffdffbe8
// Export/Global: glCurrentRC @ 0xffdffbec
// Export/Global: glContext @ 0xffdffbf0
// Export/Global: LastStatusValue @ 0xffdffbf4
// Export/Global: StaticUnicodeBuffer @ 0xffdffc00
// Export/Global: DeallocationStack @ 0xffdffe0c
// Export/Global: TlsSlots @ 0xffdffe10
// Export/Global: TlsLinks.Flink @ 0xffdfff10
// Export/Global: TlsLinks.Blink @ 0xffdfff14
// Export/Global: Vdm @ 0xffdfff18
// Export/Global: ReservedForNtRpc @ 0xffdfff1c
// Export/Global: DbgSsReserved @ 0xffdfff20
// Export/Global: HardErrorMode @ 0xffdfff28
// Export/Global: Instrumentation @ 0xffdfff2c
// Export/Global: ActivityId @ 0xffdfff50
// Export/Global: SubProcessTag @ 0xffdfff60
// Export/Global: EtwLocalData @ 0xffdfff64
// Export/Global: EtwTraceData @ 0xffdfff68
// Export/Global: WinSockData @ 0xffdfff6c
// Export/Global: GdiBatchCount @ 0xffdfff70
// Export/Global: IdealProcessorValue @ 0xffdfff74
// Export/Global: GuaranteedStackBytes @ 0xffdfff78
// Export/Global: ReservedForPerf @ 0xffdfff7c
// Export/Global: ReservedForOle @ 0xffdfff80
// Export/Global: WaitingOnLoaderLock @ 0xffdfff84
// Export/Global: SavedPriorityState @ 0xffdfff88
// Export/Global: SoftPatchPtr1 @ 0xffdfff8c
// Export/Global: ThreadPoolData @ 0xffdfff90
// Export/Global: TlsExpansionSlots @ 0xffdfff94
// Export/Global: MuiGeneration @ 0xffdfff98
// Export/Global: IsImpersonating @ 0xffdfff9c
// Export/Global: NlsCache @ 0xffdfffa0
// Export/Global: pShimData @ 0xffdfffa4
// Export/Global: HeapVirtualAffinity @ 0xffdfffa8
// Export/Global: CurrentTransactionHandle @ 0xffdfffac
// Export/Global: ActiveFrame @ 0xffdfffb0
// Export/Global: FlsData @ 0xffdfffb4
// Export/Global: PreferredLanguages @ 0xffdfffb8
// Export/Global: UserPrefLanguages @ 0xffdfffbc
// Export/Global: MergedPrefLanguages @ 0xffdfffc0
// Export/Global: MuiImpersonation @ 0xffdfffc4
// Export/Global: CrossTebFlags @ 0xffdfffc8
// Export/Global: SameTebFlags @ 0xffdfffca
// Export/Global: TxnScopeEnterCallback @ 0xffdfffcc
// Export/Global: TxnScopeExitCallback @ 0xffdfffd0
// Export/Global: TxnScopeContext @ 0xffdfffd4
// Export/Global: LockCount @ 0xffdfffd8
// Export/Global: ResourceRetValue @ 0xffdfffe0


// ========================================================
// Function: FUN_10001000 @ 10001000
// Prototype: undefined FUN_10001000(HLOCAL param_1)
// ========================================================


void __fastcall FUN_10001000(HLOCAL param_1)

{
  LONG LVar1;
  
  LVar1 = InterlockedDecrement((LONG *)((int)param_1 + 4));
  if (LVar1 == 0) {
    FUN_10002ed0(param_1);
  }
  return;
}



// ========================================================
// Function: FUN_10001020 @ 10001020
// Prototype: undefined FUN_10001020(LPCSTR param_1)
// ========================================================


void __cdecl FUN_10001020(LPCSTR param_1)

{
  HINSTANCE pHVar1;
  
  pHVar1 = ShellExecuteA((HWND)0x0,(LPCSTR)0x0,"iexplore.exe",param_1,(LPCSTR)0x0,1);
  if (pHVar1 < (HINSTANCE)0x21) {
    ShellExecuteA((HWND)0x0,(LPCSTR)0x0,param_1,(LPCSTR)0x0,(LPCSTR)0x0,1);
  }
  return;
}



// ========================================================
// Function: FUN_10001060 @ 10001060
// Prototype: uint FUN_10001060(byte param_1)
// ========================================================


uint __cdecl FUN_10001060(byte param_1)

{
  uint uVar1;
  
  uVar1 = (uint)param_1;
  if (('`' < (char)param_1) && ((char)param_1 < '{')) {
    uVar1 = uVar1 - 0x20;
  }
  return uVar1;
}



// ========================================================
// Function: FUN_10001080 @ 10001080
// Prototype: undefined4 FUN_10001080(byte * param_1, byte * param_2, int param_3)
// ========================================================


undefined4 __cdecl FUN_10001080(byte *param_1,byte *param_2,int param_3)

{
  uint uVar1;
  char extraout_CL;
  char extraout_DL;
  
  while( true ) {
    if (param_3 < 1) {
      return 0;
    }
    param_3 = param_3 + -1;
    FUN_10001060(*param_2);
    uVar1 = FUN_10001060(*param_1);
    if (extraout_CL < (char)uVar1) {
      return 1;
    }
    if ((char)uVar1 < extraout_CL) {
      return 0xffffffff;
    }
    if (extraout_DL == '\0') break;
    param_1 = param_1 + 1;
    param_2 = param_2 + 1;
  }
  return 0;
}



// ========================================================
// Function: FUN_100010e0 @ 100010e0
// Prototype: int FUN_100010e0(char * param_1)
// ========================================================


int __cdecl FUN_100010e0(char *param_1)

{
  char cVar1;
  char cVar2;
  int iVar3;
  
  cVar1 = *param_1;
  iVar3 = 0;
  if (cVar1 == '-') {
    param_1 = param_1 + 1;
  }
  cVar2 = *param_1;
  while (((cVar2 != '\0' && ('/' < cVar2)) && (cVar2 < ':'))) {
    param_1 = param_1 + 1;
    iVar3 = cVar2 + -0x30 + iVar3 * 10;
    cVar2 = *param_1;
  }
  return ((uint)(cVar1 != '-') * 2 + -1) * iVar3;
}



// ========================================================
// Function: FUN_10001130 @ 10001130
// Prototype: undefined * FUN_10001130(void)
// ========================================================


undefined * FUN_10001130(void)

{
  char *pcVar1;
  char cVar2;
  int iVar3;
  char *pcVar4;
  undefined1 *puVar5;
  char *pcVar6;
  
  lstrcpyA(&DAT_10005280,PTR_s_Software_GameHouse__1000500c);
  puVar5 = &DAT_10005178;
  pcVar6 = &DAT_10005178;
  cVar2 = DAT_10005178;
  while (cVar2 != '\0') {
    if ((cVar2 == '/') || (cVar2 == '\\')) {
      pcVar6 = puVar5 + 1;
    }
    pcVar4 = puVar5 + 1;
    puVar5 = puVar5 + 1;
    cVar2 = *pcVar4;
  }
  iVar3 = lstrlenA(&DAT_10005280);
  pcVar4 = &DAT_10005280 + iVar3;
  cVar2 = *pcVar6;
  while ((cVar2 != '\0' && (cVar2 != '.'))) {
    *pcVar4 = cVar2;
    pcVar1 = pcVar6 + 1;
    pcVar4 = pcVar4 + 1;
    pcVar6 = pcVar6 + 1;
    cVar2 = *pcVar1;
  }
  *pcVar4 = '\0';
  return &DAT_10005280;
}



// ========================================================
// Function: FUN_100011a0 @ 100011a0
// Prototype: bool FUN_100011a0(char * param_1)
// ========================================================


bool __cdecl FUN_100011a0(char *param_1)

{
  char *pcVar1;
  char cVar2;
  int iVar3;
  
  iVar3 = 0;
  cVar2 = *param_1;
  while (('\0' < cVar2 && (cVar2 < '!'))) {
    pcVar1 = param_1 + 1;
    param_1 = param_1 + 1;
    cVar2 = *pcVar1;
  }
  cVar2 = *param_1;
  while (cVar2 != '\0') {
    param_1 = param_1 + 1;
    if (cVar2 != '-') {
      if ((((cVar2 < 'a') || ('z' < cVar2)) && ((cVar2 < 'A' || ('Z' < cVar2)))) &&
         ((cVar2 < '0' || ('9' < cVar2)))) break;
      iVar3 = iVar3 + 1;
    }
    cVar2 = *param_1;
  }
  return iVar3 == 0xf;
}



// ========================================================
// Function: FUN_100011f0 @ 100011f0
// Prototype: undefined FUN_100011f0(LPBYTE param_1, int param_2)
// ========================================================


void __cdecl FUN_100011f0(LPBYTE param_1,int param_2)

{
  LPCSTR lpSubKey;
  LSTATUS LVar1;
  DWORD ulOptions;
  REGSAM samDesired;
  HKEY *phkResult;
  HKEY local_c;
  DWORD local_8;
  DWORD local_4;
  
  phkResult = &local_c;
  samDesired = 1;
  ulOptions = 0;
  lpSubKey = FUN_10001130();
  LVar1 = RegOpenKeyExA((HKEY)0x80000001,lpSubKey,ulOptions,samDesired,phkResult);
  if (LVar1 != 0) {
    lstrcpyA((LPSTR)param_1,"");
    return;
  }
  local_8 = param_2 - 1;
  LVar1 = RegQueryValueExA(local_c,"ONEXIT",(LPDWORD)0x0,&local_4,param_1,&local_8);
  if (LVar1 != 0) {
    RegCloseKey(local_c);
    lstrcpyA((LPSTR)param_1,"");
    return;
  }
  RegCloseKey(local_c);
  return;
}



// ========================================================
// Function: FUN_10001280 @ 10001280
// Prototype: undefined * FUN_10001280(void)
// ========================================================


undefined * FUN_10001280(void)

{
  bool bVar1;
  LPCSTR lpSubKey;
  LSTATUS LVar2;
  int iVar3;
  DWORD local_c;
  HKEY local_8;
  DWORD local_4;
  
  DAT_10005680 = 0;
  local_8 = (HKEY)0x0;
  lpSubKey = FUN_10001130();
  bVar1 = false;
  DAT_10005680 = 0;
  LVar2 = RegOpenKeyExA((HKEY)0x80000002,lpSubKey,0,0x20019,&local_8);
  if (LVar2 == 0) {
    local_c = 0x3ff;
    LVar2 = RegQueryValueExA(local_8,"Registration",(LPDWORD)0x0,&local_4,&DAT_10005680,&local_c);
    if (LVar2 == 0) {
      if (0 < (int)(local_c - 1)) {
        iVar3 = 0;
        do {
          if (((char)(&DAT_10005680)[iVar3] < ' ') || ('~' < (char)(&DAT_10005680)[iVar3])) {
            (&DAT_10005680)[iVar3] = 0x20;
          }
          iVar3 = iVar3 + 1;
        } while (iVar3 < (int)(local_c - 1));
      }
      DAT_10005078 = '\0';
      local_c = 0xff;
      RegQueryValueExA(local_8,"RegFault",(LPDWORD)0x0,&local_4,(LPBYTE)&DAT_10005078,&local_c);
      if (DAT_10005078 != '\0') {
        DAT_10005680 = 0;
      }
      DAT_10005078 = '\0';
      local_c = 0xff;
      RegQueryValueExA(local_8,"RegName",(LPDWORD)0x0,&local_4,(LPBYTE)&DAT_10005078,&local_c);
      if (DAT_10005078 == '\0') {
        DAT_10005680 = 0;
      }
      bVar1 = true;
    }
    RegCloseKey(local_8);
    if (bVar1) {
      return &DAT_10005680;
    }
  }
  LVar2 = RegOpenKeyExA((HKEY)0x80000001,lpSubKey,0,0x20019,&local_8);
  if (LVar2 == 0) {
    local_c = 0x3ff;
    LVar2 = RegQueryValueExA(local_8,"Registration",(LPDWORD)0x0,&local_4,&DAT_10005680,&local_c);
    if (LVar2 == 0) {
      local_c = 0xff;
      DAT_10005078 = '\0';
      RegQueryValueExA(local_8,"RegFault",(LPDWORD)0x0,&local_4,(LPBYTE)&DAT_10005078,&local_c);
      if (DAT_10005078 != '\0') {
        DAT_10005680 = 0;
      }
      local_c = 0xff;
      DAT_10005078 = '\0';
      RegQueryValueExA(local_8,"RegName",(LPDWORD)0x0,&local_4,(LPBYTE)&DAT_10005078,&local_c);
      if (DAT_10005078 == '\0') {
        DAT_10005680 = 0;
      }
    }
    RegCloseKey(local_8);
  }
  return &DAT_10005680;
}



// ========================================================
// Function: FUN_10001470 @ 10001470
// Prototype: undefined FUN_10001470(char * param_1, int * param_2)
// ========================================================


void __cdecl FUN_10001470(char *param_1,int *param_2)

{
  char *pcVar1;
  int iVar2;
  int iVar3;
  int iVar4;
  char cVar5;
  _union_530 local_24 [8];
  ushort local_2;
  
  GetSystemInfo((LPSYSTEM_INFO)&local_24[0].s);
  iVar2 = GetKeyboardType(2);
  iVar3 = GetKeyboardType(1);
  iVar4 = GetKeyboardType(0);
  *param_2 = (uint)local_2 + iVar4 + local_24[0].dwOemId + iVar2 + iVar3;
  cVar5 = *param_1;
  while (cVar5 != '\0') {
    cVar5 = *param_1;
    iVar2 = *param_2;
    *param_2 = iVar2 + cVar5;
    iVar2 = (iVar2 + cVar5) % 0x24;
    if (iVar2 < 0) {
      cVar5 = 'A';
    }
    else if (iVar2 < 0x1a) {
      cVar5 = (char)iVar2 + 'A';
    }
    else {
      cVar5 = (char)iVar2 + '\x16';
    }
    *param_1 = cVar5;
    pcVar1 = param_1 + 1;
    param_1 = param_1 + 1;
    cVar5 = *pcVar1;
  }
  return;
}



// ========================================================
// Function: FUN_100014f0 @ 100014f0
// Prototype: undefined FUN_100014f0(LPSTR param_1, LPCSTR param_2)
// ========================================================


void __cdecl FUN_100014f0(LPSTR param_1,LPCSTR param_2)

{
  int local_60;
  CHAR local_5c [32];
  CHAR local_3c [60];
  
  lstrcpyA(local_3c,param_1);
  FUN_10001470(local_3c,&local_60);
  if (param_2 == (LPCSTR)0x0) {
    wsprintfA(param_1,"ne%si.dll-%s-%x",&DAT_10004290,local_3c,local_60);
    return;
  }
  lstrcpyA(local_5c,param_2);
  FUN_10001470(local_5c,(int *)&param_2);
  wsprintfA(param_1,"ne%si.dll-%s-%s-%x",&DAT_10004290,local_5c,local_3c,local_60);
  return;
}



// ========================================================
// Function: FUN_10001590 @ 10001590
// Prototype: uint FUN_10001590(LPCSTR param_1, LPCSTR param_2, uint param_3, undefined4 * param_4)
// ========================================================


uint __cdecl FUN_10001590(LPCSTR param_1,LPCSTR param_2,uint param_3,undefined4 *param_4)

{
  UINT UVar1;
  uint uVar2;
  
  UVar1 = GetProfileIntA(param_1,param_2,(param_3 + 0x4b) * 0x10000 | param_3 ^ 0x315);
  uVar2 = (UVar1 >> 0x10 & 0xff) - 0x4b;
  *param_4 = 0;
  if ((UVar1 & 0xffff) != (uVar2 ^ 0x315)) {
    uVar2 = 0;
  }
  if ((int)param_3 < (int)uVar2) {
    uVar2 = 0;
  }
  return uVar2;
}



// ========================================================
// Function: FUN_100015f0 @ 100015f0
// Prototype: undefined FUN_100015f0(LPCSTR param_1, LPCSTR param_2, uint param_3, int param_4)
// ========================================================


void __cdecl FUN_100015f0(LPCSTR param_1,LPCSTR param_2,uint param_3,int param_4)

{
  CHAR local_c [12];
  
  wsprintfA(local_c,"%u",((param_3 - param_4) + 0x4b) * 0x10000 | param_3 ^ 0x315 | param_4 << 0x18)
  ;
  WriteProfileStringA(param_1,param_2,local_c);
  return;
}



// ========================================================
// Function: FUN_10001640 @ 10001640
// Prototype: undefined FUN_10001640(void)
// ========================================================


void FUN_10001640(void)

{
  LPCSTR lpSubKey;
  LSTATUS LVar1;
  undefined8 uVar2;
  HKEY local_1c;
  int local_18;
  int local_14 [3];
  _FILETIME local_8;
  
  lpSubKey = FUN_10001130();
  DAT_10005000 = 1;
  LVar1 = RegOpenKeyExA((HKEY)0x80000002,lpSubKey,0,0xf003f,&local_1c);
  if ((((LVar1 != 0) && (LVar1 = RegCreateKeyA((HKEY)0x80000002,lpSubKey,&local_1c), LVar1 != 0)) &&
      (LVar1 = RegOpenKeyExA((HKEY)0x80000001,lpSubKey,0,0xf003f,&local_1c), LVar1 != 0)) &&
     (LVar1 = RegCreateKeyA((HKEY)0x80000001,lpSubKey,&local_1c), LVar1 != 0)) {
    return;
  }
  GetSystemTimeAsFileTime(&local_8);
  uVar2 = __alldiv(local_8.dwLowDateTime,local_8.dwHighDateTime,0x2a69c000,0xc9);
  local_14[0] = (int)uVar2;
  local_18 = 0;
  local_14[1] = 4;
  LVar1 = RegQueryValueExA(local_1c,"FirstDay",(LPDWORD)0x0,(LPDWORD)(local_14 + 2),
                           (LPBYTE)&local_18,(LPDWORD)(local_14 + 1));
  if (LVar1 != 0) {
    RegSetValueExA(local_1c,"FirstDay",0,4,(BYTE *)local_14,4);
    RegCloseKey(local_1c);
    return;
  }
  DAT_10005000 = local_14[0] - local_18;
  RegCloseKey(local_1c);
  return;
}



// ========================================================
// Function: FUN_10001770 @ 10001770
// Prototype: undefined FUN_10001770(void)
// ========================================================


void FUN_10001770(void)

{
  undefined *lpSubKey;
  LSTATUS LVar1;
  int iVar2;
  HKEY local_18;
  DWORD local_14;
  DWORD local_10;
  int local_c [3];
  
  lpSubKey = PTR_s_Software_GameHouse__1000500c;
  LVar1 = RegOpenKeyExA((HKEY)0x80000001,PTR_s_Software_GameHouse__1000500c,0,1,&local_18);
  if ((LVar1 == 0) || (LVar1 = RegCreateKeyA((HKEY)0x80000001,lpSubKey,&local_18), LVar1 == 0)) {
    local_14 = 10;
    LVar1 = RegQueryValueExA(local_18,"AFF",(LPDWORD)0x0,&local_10,(LPBYTE)local_c,&local_14);
    iVar2 = DAT_10005004;
    if ((LVar1 == 0) &&
       ((iVar2 = local_c[0], local_10 != 4 && (iVar2 = DAT_10005004, local_10 == 1)))) {
      iVar2 = FUN_100010e0((char *)local_c);
    }
    DAT_10005004 = iVar2;
    RegCloseKey(local_18);
  }
  return;
}



// ========================================================
// Function: FUN_10001810 @ 10001810
// Prototype: undefined4 FUN_10001810(BYTE * param_1, BYTE * param_2)
// ========================================================


undefined4 __cdecl FUN_10001810(BYTE *param_1,BYTE *param_2)

{
  LPCSTR lpSubKey;
  LSTATUS LVar1;
  int iVar2;
  HKEY local_70;
  DWORD local_6c;
  DWORD local_68;
  BYTE local_64 [100];
  
  lpSubKey = FUN_10001130();
  LVar1 = RegOpenKeyExA((HKEY)0x80000002,lpSubKey,0,0xf003f,&local_70);
  if ((((LVar1 != 0) && (LVar1 = RegCreateKeyA((HKEY)0x80000002,lpSubKey,&local_70), LVar1 != 0)) &&
      (LVar1 = RegOpenKeyExA((HKEY)0x80000001,lpSubKey,0,0xf003f,&local_70), LVar1 != 0)) &&
     (LVar1 = RegCreateKeyA((HKEY)0x80000001,lpSubKey,&local_70), LVar1 != 0)) {
    return 0;
  }
  iVar2 = lstrcmpA((LPCSTR)param_1,"HACKER");
  if (iVar2 == 0) {
    RegSetValueExA(local_70,"RegFault",0,1,"OK",3);
    RegCloseKey(local_70);
    return 0;
  }
  iVar2 = lstrlenA((LPCSTR)param_1);
  RegSetValueExA(local_70,"Registration",0,1,param_1,iVar2 + 1);
  iVar2 = lstrlenA((LPCSTR)param_2);
  RegSetValueExA(local_70,"RegName",0,1,param_2,iVar2 + 1);
  local_64[0] = '\0';
  local_6c = 99;
  RegQueryValueExA(local_70,"RegFault",(LPDWORD)0x0,&local_68,local_64,&local_6c);
  if (local_64[0] != '\0') {
    RegCloseKey(local_70);
    return 0;
  }
  DAT_10005070 = 1;
  DAT_10005028 = 0;
  RegCloseKey(local_70);
  return 1;
}



// ========================================================
// Function: isTrial @ 10001980
// Prototype: undefined4 isTrial(void)
// ========================================================


undefined4 isTrial(void)

{
                    /* 0x1980  9  isTrial */
  return DAT_10005028;
}



// ========================================================
// Function: FUN_10001990 @ 10001990
// Prototype: undefined FUN_10001990(byte * param_1, byte * param_2, byte * param_3)
// ========================================================


void __cdecl FUN_10001990(byte *param_1,byte *param_2,byte *param_3)

{
  byte bVar1;
  int iVar2;
  int iVar3;
  int iVar4;
  byte *pbVar5;
  byte *pbVar6;
  
  iVar2 = lstrlenA((LPCSTR)param_2);
  iVar3 = lstrlenA((LPCSTR)param_3);
  bVar1 = *param_1;
  while (bVar1 != 0) {
    iVar4 = FUN_10001080(param_1,param_2,iVar2);
    if (iVar4 == 0) {
      if (iVar2 != iVar3) {
        if (iVar3 < iVar2) {
          bVar1 = param_1[iVar2];
          pbVar5 = param_1 + iVar3;
          if (bVar1 != 0) {
            iVar4 = iVar2 - (int)pbVar5;
            do {
              *pbVar5 = bVar1;
              bVar1 = pbVar5[(int)(param_1 + iVar4 + 1)];
              pbVar5 = pbVar5 + 1;
            } while (bVar1 != 0);
          }
          *pbVar5 = 0;
        }
        else {
          iVar4 = lstrlenA((LPCSTR)(param_1 + iVar2));
          pbVar5 = param_1 + iVar3 + iVar4;
          pbVar6 = param_1 + iVar2 + iVar4;
          if (0 < iVar4) {
            do {
              *pbVar5 = *pbVar6;
              pbVar5 = pbVar5 + 1;
              pbVar6 = pbVar6 + 1;
              iVar4 = iVar4 + -1;
            } while (iVar4 != 0);
          }
        }
      }
      iVar4 = iVar3;
      pbVar5 = param_3;
      if (0 < iVar3) {
        do {
          *param_1 = *pbVar5;
          param_1 = param_1 + 1;
          iVar4 = iVar4 + -1;
          pbVar5 = pbVar5 + 1;
        } while (iVar4 != 0);
      }
      param_1 = param_1 + -1;
    }
    pbVar5 = param_1 + 1;
    param_1 = param_1 + 1;
    bVar1 = *pbVar5;
  }
  return;
}



// ========================================================
// Function: DecrementTrial @ 10001a40
// Prototype: undefined4 DecrementTrial(void)
// ========================================================


undefined4 DecrementTrial(void)

{
  int iVar1;
  uint uVar2;
  int local_124;
  CHAR local_120 [32];
  CHAR local_100 [256];
  
                    /* 0x1a40  1  DecrementTrial */
  iVar1 = isTrial();
  if (iVar1 == 0) {
    return 1;
  }
  if (DAT_10005064 == 0) {
    uVar2 = 0x3c;
  }
  else {
    uVar2 = DAT_10005020;
    if (DAT_10005064 == 1) {
      uVar2 = 10;
    }
  }
  lstrcpyA(local_100,PTR_s_TRIAL_10005018);
  FUN_100014f0(local_100,(LPCSTR)0x0);
  wsprintfA(local_120,"ne%sc%c",&DAT_1000429c,0x6b);
  local_124 = 0;
  uVar2 = FUN_10001590(local_120,local_100,uVar2,&local_124);
  DAT_10005024 = uVar2;
  if (0 < (int)uVar2) {
    DAT_10005024 = uVar2 - 1;
    iVar1 = FUN_100015f0(local_120,local_100,uVar2 - 1,local_124);
    if (iVar1 != 0) {
      return 1;
    }
    DAT_10005024 = 0;
  }
  return 0;
}



// ========================================================
// Function: GetLicensee @ 10001b20
// Prototype: undefined GetLicensee(LPSTR param_1, int param_2)
// ========================================================


void __cdecl GetLicensee(LPSTR param_1,int param_2)

{
  int iVar1;
  
                    /* 0x1b20  4  GetLicensee */
  iVar1 = isTrial();
  if (iVar1 != 0) {
    *param_1 = '\0';
    return;
  }
  lstrcpynA(param_1,&DAT_10005078,param_2);
  param_1[param_2 + -1] = '\0';
  return;
}



// ========================================================
// Function: TrialsRemaining @ 10001b50
// Prototype: undefined4 TrialsRemaining(void)
// ========================================================


undefined4 TrialsRemaining(void)

{
                    /* 0x1b50  7  TrialsRemaining */
  return DAT_10005024;
}



// ========================================================
// Function: getTrialString @ 10001b60
// Prototype: undefined getTrialString(LPSTR param_1)
// ========================================================


void __cdecl getTrialString(LPSTR param_1)

{
  undefined *puVar1;
  UINT uID;
  CHAR local_400 [1024];
  
                    /* 0x1b60  8  getTrialString */
  if (DAT_10005024 < 1) {
    if ((DAT_10005064 == 0) || (DAT_10005064 == 2)) {
      uID = 0x1b;
    }
    else {
      uID = 2;
    }
    LoadStringA(DAT_10005ad4,uID,local_400,0x400);
    puVar1 = PTR_s_PRODUCT_10005014;
  }
  else {
    if ((DAT_10005064 == 0) || (DAT_10005064 == 2)) {
      LoadStringA(DAT_10005ad4,0x1c,local_400,0x400);
      wsprintfA(param_1,local_400,DAT_10005024);
      return;
    }
    LoadStringA(DAT_10005ad4,7,local_400,0x400);
    puVar1 = (undefined *)(DAT_10005024 + -1);
  }
  wsprintfA(param_1,local_400,puVar1);
  return;
}



// ========================================================
// Function: FUN_10001c40 @ 10001c40
// Prototype: undefined FUN_10001c40(LONG * param_1)
// ========================================================


void __fastcall FUN_10001c40(LONG *param_1)

{
  LONG LVar1;
  
  LVar1 = InterlockedDecrement(param_1);
  if ((LVar1 == 0) && (param_1 != (LONG *)0x0)) {
    FUN_10003b00((int)param_1);
    FUN_10002ed0(param_1);
  }
  return;
}



// ========================================================
// Function: FUN_10001c70 @ 10001c70
// Prototype: undefined4 FUN_10001c70(LPCSTR param_1, int param_2)
// ========================================================


undefined4 __cdecl FUN_10001c70(LPCSTR param_1,int param_2)

{
  char *pcVar1;
  char cVar2;
  bool bVar3;
  int iVar4;
  LONG *pLVar5;
  undefined4 *puVar6;
  char *pcVar7;
  undefined4 local_47c [6];
  char local_464;
  char acStack_463 [99];
  CHAR local_400 [1024];
  
  cVar2 = *PTR_s_CHONGCHINGBAK_1000501c;
  pcVar7 = PTR_s_CHONGCHINGBAK_1000501c;
  while (cVar2 != '\0') {
    iVar4 = lstrcmpiA(param_1,pcVar7);
    if (iVar4 == 0) {
      return 1;
    }
    iVar4 = lstrlenA(pcVar7);
    pcVar7 = pcVar7 + iVar4 + 1;
    cVar2 = *pcVar7;
  }
  if ((param_2 != 0) && (iVar4 = FUN_10003670(), iVar4 != 0)) {
    bVar3 = false;
    lstrcpyA(local_400,"http://store.gamehouse.com/checkban.jsp?name=");
    lstrcatA(local_400,param_1);
    FUN_10003bc0(local_47c,local_400);
    pLVar5 = (LONG *)FUN_10003bf0(local_47c);
    if (pLVar5 != (LONG *)0x0) {
      puVar6 = (undefined4 *)FUN_10003ba0((int)pLVar5);
      if (puVar6 != (undefined4 *)0x0) {
        (**(code **)*puVar6)(&local_464,0,100);
        pcVar7 = &local_464;
        while ((local_464 != '\0' && ((local_464 < ' ' || ('z' < local_464))))) {
          pcVar1 = pcVar7 + 1;
          pcVar7 = pcVar7 + 1;
          local_464 = *pcVar1;
        }
        if ((((*pcVar7 == 'H') && (pcVar7[1] == 'A')) && (pcVar7[2] == 'C')) && (pcVar7[3] == 'K'))
        {
          bVar3 = true;
        }
        FUN_10001000(puVar6);
      }
      FUN_10001c40(pLVar5);
      if (bVar3) {
        FUN_10003680(local_47c);
        return 1;
      }
    }
    FUN_10003680(local_47c);
  }
  return 0;
}



// ========================================================
// Function: FUN_10001db0 @ 10001db0
// Prototype: LPSTR FUN_10001db0(LPSTR param_1, char * param_2, byte * param_3, int param_4)
// ========================================================


LPSTR __cdecl FUN_10001db0(LPSTR param_1,char *param_2,byte *param_3,int param_4)

{
  byte bVar1;
  char *pcVar2;
  char cVar3;
  LPSTR pCVar4;
  int iVar5;
  LPSTR pCVar6;
  byte extraout_CL;
  int iVar7;
  int extraout_EDX;
  uint uVar8;
  char *pcVar9;
  LPCSTR lpString;
  CHAR local_100 [256];
  
  cVar3 = *param_2;
  iVar7 = 0;
  uVar8 = 0;
  while ((cVar3 != '\0' && (iVar7 < 0xff))) {
    if ((cVar3 < 'a') || ('z' < cVar3)) {
      if (('@' < cVar3) && (cVar3 < '[')) {
        uVar8 = iVar7 + cVar3 + uVar8 * 4;
        goto LAB_10001df8;
      }
    }
    else {
      uVar8 = iVar7 + cVar3 + -0x20 + uVar8 * 4;
      cVar3 = cVar3 + -0x20;
LAB_10001df8:
      local_100[iVar7] = cVar3;
      iVar7 = iVar7 + 1;
    }
    cVar3 = param_2[1];
    param_2 = param_2 + 1;
  }
  uVar8 = uVar8 & 0x7fffffff;
  if (uVar8 == 0) {
    *param_1 = '\0';
    return param_1;
  }
  local_100[iVar7] = '\0';
  iVar7 = FUN_10001c70(local_100,param_4);
  if (iVar7 != 0) {
    pCVar4 = lstrcpyA(param_1,"HACKER");
    return pCVar4;
  }
  iVar7 = (int)((longlong)(ulonglong)uVar8 % (longlong)DAT_10005008);
  lpString = DAT_10005060;
  if (0 < iVar7) {
    do {
      iVar5 = lstrlenA(lpString);
      iVar7 = iVar7 + -1;
      lpString = lpString + iVar5 + 1;
    } while (iVar7 != 0);
  }
  for (; 99999 < uVar8; uVar8 = (int)uVar8 >> 1) {
  }
  lstrcpyA(local_100,lpString);
  lstrcatA(local_100,"%05d");
  wsprintfA(param_1,local_100,uVar8);
  pCVar6 = (LPSTR)lstrlenA(s_ZXHYGKLQ9867WEPRCDSANMJBVFTU5342_10005030);
  cVar3 = *param_1;
  pcVar2 = param_1;
  pCVar4 = pCVar6;
  while (pcVar9 = param_1, cVar3 != '\0') {
    pCVar4 = (LPSTR)((int)*pcVar2 / (int)pCVar6);
    *pcVar2 = s_ZXHYGKLQ9867WEPRCDSANMJBVFTU5342_10005030[(int)*pcVar2 % (int)pCVar6];
    cVar3 = pcVar2[1];
    pcVar2 = pcVar2 + 1;
  }
  while( true ) {
    while( true ) {
      if ((*pcVar9 == '\0') && (*param_3 == 0)) {
        return pCVar4;
      }
      bVar1 = *param_3;
      pCVar4 = (LPSTR)(uint)bVar1;
      if (((char)bVar1 < '0') || ('z' < (char)bVar1)) break;
      uVar8 = FUN_10001060(bVar1);
      pCVar4 = (LPSTR)FUN_10001060(extraout_CL);
      if ((char)pCVar4 != (char)uVar8) goto LAB_10001f37;
      param_3 = (byte *)(extraout_EDX + 1);
      pcVar9 = pcVar9 + 1;
    }
    if (bVar1 == 0) break;
    param_3 = param_3 + 1;
  }
LAB_10001f37:
  *param_1 = '\0';
  return pCVar4;
}



// ========================================================
// Function: FUN_10001f50 @ 10001f50
// Prototype: undefined FUN_10001f50(int param_1)
// ========================================================


void __cdecl FUN_10001f50(int param_1)

{
  uint uVar1;
  int iVar2;
  int local_524;
  CHAR local_520 [32];
  CHAR local_500 [256];
  CHAR local_400 [512];
  CHAR local_200 [512];
  
  if (DAT_10005070 == 0) {
    DAT_10005028 = 1;
    lstrcpyA(local_500,PTR_s_TRIAL_10005018);
    FUN_100014f0(local_500,(LPCSTR)0x0);
    wsprintfA(local_520,"ne%sc%c",&DAT_1000429c,0x6b);
    FUN_10001640();
    FUN_10001770();
    if (DAT_10005064 == 0) {
      uVar1 = 0x3c;
    }
    else {
      uVar1 = DAT_10005020;
      if (DAT_10005064 == 1) {
        uVar1 = 10;
      }
    }
    local_524 = 0;
    DAT_10005024 = FUN_10001590(local_520,local_500,uVar1,&local_524);
    if (param_1 != 0) {
      uVar1 = DAT_10005024;
      if ((DAT_10005064 == 1) && (DAT_10005024 != 0)) {
        uVar1 = DAT_10005024 - 1;
      }
      uVar1 = FUN_100015f0(local_520,local_500,uVar1,local_524);
      if (uVar1 == 0) {
        DAT_10005024 = uVar1;
        DAT_10005068 = uVar1;
        LoadStringA(DAT_10005ad4,0x1a,local_400,0x200);
        iVar2 = FUN_10002af0(DAT_10005ad4,local_400);
        if (iVar2 != 2) {
          return;
        }
        FUN_10002a50();
        return;
      }
    }
    if (((DAT_10005028 != 0) && (param_1 != 0)) && (DAT_10005024 == 0)) {
      getTrialString(local_400);
      if (0 < DAT_10005068) {
        iVar2 = lstrlenA(local_400);
        LoadStringA(DAT_10005ad4,0x1e,local_200,0x200);
        wsprintfA(local_400 + iVar2,local_200,DAT_10005068);
      }
      iVar2 = FUN_10002af0(DAT_10005ad4,local_400);
      if (iVar2 == 2) {
        FUN_10002a50();
        return;
      }
    }
  }
  return;
}



// ========================================================
// Function: FUN_10002140 @ 10002140
// Prototype: undefined4 FUN_10002140(void)
// ========================================================


undefined4 FUN_10002140(void)

{
  byte *lpString;
  DWORD DVar1;
  int iVar2;
  byte local_400 [1024];
  
  lpString = FUN_10001280();
  if ((lpString != (byte *)0x0) && (*lpString != 0)) {
    local_400[0] = 0;
    DVar1 = GetTickCount();
    FUN_10001db0((LPSTR)local_400,&DAT_10005078,lpString,(uint)((DVar1 >> 7) % 0x14 == 1));
    iVar2 = lstrlenA((LPCSTR)lpString);
    iVar2 = FUN_10001080(local_400,lpString,iVar2);
    if (iVar2 == 0) {
      DAT_10005028 = 0;
      DAT_10005070 = 1;
      return 0;
    }
  }
  FUN_10001f50(1);
  if ((DAT_10005028 != 0) && (DAT_10005024 == 0)) {
    return 1;
  }
  return 0;
}



// ========================================================
// Function: FUN_100021f0 @ 100021f0
// Prototype: undefined FUN_100021f0(byte * param_1)
// ========================================================


void __cdecl FUN_100021f0(byte *param_1)

{
  undefined4 uVar1;
  byte local_14 [20];
  
  uVar1 = TrialsRemaining();
  wsprintfA((LPSTR)local_14,"%d",uVar1);
  FUN_10001990(param_1,(byte *)"%MINUTES%",local_14);
  wsprintfA((LPSTR)local_14,"%d",DAT_10005000);
  FUN_10001990(param_1,(byte *)"%DAYS%",local_14);
  wsprintfA((LPSTR)local_14,"%d",DAT_10005004);
  FUN_10001990(param_1,(byte *)"%AFFIL%",local_14);
  return;
}



// ========================================================
// Function: GetPurchaseURL @ 10002270
// Prototype: undefined GetPurchaseURL(byte * param_1, int param_2)
// ========================================================


void __cdecl GetPurchaseURL(byte *param_1,int param_2)

{
  LPCSTR pCVar1;
  LSTATUS LVar2;
  DWORD DVar3;
  REGSAM RVar4;
  HKEY *ppHVar5;
  HKEY local_c;
  DWORD local_8;
  DWORD local_4;
  
                    /* 0x2270  5  GetPurchaseURL */
  ppHVar5 = &local_c;
  RVar4 = 1;
  DVar3 = 0;
  pCVar1 = FUN_10001130();
  LVar2 = RegOpenKeyExA((HKEY)0x80000002,pCVar1,DVar3,RVar4,ppHVar5);
  if (LVar2 == 0) {
    local_8 = param_2 - 1;
    LVar2 = RegQueryValueExA(local_c,"REGZ",(LPDWORD)0x0,&local_4,param_1,&local_8);
    RegCloseKey(local_c);
    if (LVar2 == 0) goto LAB_1000233e;
  }
  ppHVar5 = &local_c;
  RVar4 = 1;
  DVar3 = 0;
  local_c = (HKEY)0x0;
  pCVar1 = FUN_10001130();
  LVar2 = RegOpenKeyExA((HKEY)0x80000001,pCVar1,DVar3,RVar4,ppHVar5);
  if (LVar2 == 0) {
    local_8 = param_2 - 1;
    LVar2 = RegQueryValueExA(local_c,"REGZ",(LPDWORD)0x0,&local_4,param_1,&local_8);
    if (LVar2 == 0) {
      RegCloseKey(local_c);
      return;
    }
    RegCloseKey(local_c);
  }
  lstrcpyA((LPSTR)param_1,PTR_s_GSZLINK_10005010);
LAB_1000233e:
  FUN_100021f0(param_1);
  return;
}



// ========================================================
// Function: FUN_10002360 @ 10002360
// Prototype: undefined4 FUN_10002360(HWND param_1, INT_PTR param_2)
// ========================================================


undefined4 __cdecl FUN_10002360(HWND param_1,INT_PTR param_2)

{
  INT_PTR *pIVar1;
  
  pIVar1 = (INT_PTR *)GetWindowLongA(param_1,8);
  if (pIVar1 == (INT_PTR *)0x0) {
    EndDialog(param_1,param_2);
    return 1;
  }
  *pIVar1 = param_2;
  DestroyWindow(param_1);
  return 1;
}



// ========================================================
// Function: FUN_100023a0 @ 100023a0
// Prototype: undefined4 FUN_100023a0(HWND param_1, int param_2, uint param_3, LPCSTR param_4)
// ========================================================


undefined4 FUN_100023a0(HWND param_1,int param_2,uint param_3,LPCSTR param_4)

{
  bool bVar1;
  uint uVar2;
  UINT UVar3;
  HWND pHVar4;
  HWND pHVar5;
  BOOL BVar6;
  HWND hWnd;
  undefined3 extraout_var;
  HGLOBAL hMem;
  LPSTR lpString1;
  HMODULE hInst;
  HICON lParam;
  int iVar7;
  LPCSTR lpszExeFileName;
  HICON wParam;
  LPARAM lParam_00;
  tagRECT local_9ac;
  int local_99c;
  int local_998;
  int local_994;
  int local_990;
  BYTE local_980 [128];
  BYTE local_900 [256];
  byte local_800 [1024];
  CHAR local_400 [1024];
  
  if (param_2 == 0x110) {
    SetWindowLongA(param_1,8,0);
    UVar3 = 0;
    lpszExeFileName = &DAT_10005178;
    hInst = GetModuleHandleA((LPCSTR)0x0);
    lParam = ExtractIconA(hInst,lpszExeFileName,UVar3);
    lParam_00 = 0;
    UVar3 = 0x170;
    wParam = lParam;
    pHVar4 = GetDlgItem(param_1,0x3ef);
    SendMessageA(pHVar4,UVar3,(WPARAM)wParam,lParam_00);
    SendMessageA(param_1,0x80,1,(LPARAM)lParam);
    SendMessageA(param_1,0x80,0,(LPARAM)lParam);
    pHVar4 = GetDlgItem(param_1,0x3eb);
    if (pHVar4 != (HWND)0x0) {
      EnableWindow(pHVar4,0);
    }
    if (param_4 != (LPCSTR)0x0) {
      SetDlgItemTextA(param_1,0x3ec,param_4);
    }
    SystemParametersInfoA(0x30,0,&local_99c,0);
    GetWindowRect(param_1,&local_9ac);
    pHVar5 = (HWND)0xffffffff;
    pHVar4 = GetDlgItem(param_1,1000);
    if (pHVar4 != (HWND)0x0) {
      pHVar5 = (HWND)0xfffffffe;
    }
    SetWindowPos(param_1,pHVar5,((local_9ac.left - local_9ac.right) + local_99c + local_994) / 2,
                 ((local_9ac.top - local_9ac.bottom) + local_998 + local_990) / 2,0,0,1);
    GetWindowTextA(param_1,(LPSTR)local_800,0x3ff);
    wsprintfA(local_400,(LPCSTR)local_800,PTR_s_PRODUCT_10005014);
    SetWindowTextA(param_1,local_400);
    if (DAT_10005024 != 0) {
      return 1;
    }
    if (DAT_10005068 != 0) {
      return 1;
    }
    if (DAT_1000506c != 0) {
      return 1;
    }
    LoadStringA(DAT_10005ad4,0x1d,(LPSTR)local_980,100);
    SetDlgItemTextA(param_1,0x3ed,(LPCSTR)local_980);
    return 1;
  }
  if (param_2 != 0x111) {
    return 0;
  }
  uVar2 = param_3 & 0xffff;
  if (uVar2 < 0x3ec) {
    if (uVar2 == 0x3eb) {
      GetDlgItemTextA(param_1,1000,(LPSTR)local_980,0x7f);
      GetDlgItemTextA(param_1,0x3e9,(LPSTR)&local_99c,0x18);
      if (local_980[0] == '\0') {
        return 1;
      }
      if ((byte)local_99c == 0) {
        return 1;
      }
      bVar1 = FUN_100011a0((char *)&local_99c);
      if (CONCAT31(extraout_var,bVar1) == 0) {
        LoadStringA(DAT_10005ad4,0xc,(LPSTR)local_800,0x400);
        UVar3 = 0;
      }
      else {
        FUN_10001db0((LPSTR)local_900,(char *)local_980,(byte *)&local_99c,1);
        if ((local_900[0] != '\0') && (iVar7 = FUN_10001810(local_900,local_980), iVar7 != 0)) {
          FUN_10002360(param_1,0x3eb);
          return 1;
        }
        LoadStringA(DAT_10005ad4,10,(LPSTR)local_800,0x400);
        MessageBeep(0x30);
        UVar3 = 0x10;
      }
      MessageBoxA(param_1,(LPCSTR)local_800,PTR_s_PRODUCT_10005014,UVar3);
      return 1;
    }
    if (2 < uVar2) {
      if (uVar2 < 1000) {
        return 1;
      }
      if (0x3e9 < uVar2) {
        return 1;
      }
      if (param_3 >> 0x10 != 0x300) {
        return 1;
      }
      UVar3 = GetDlgItemTextA(param_1,1000,(LPSTR)&local_9ac,9);
      if ((UVar3 == 0) || (UVar3 = GetDlgItemTextA(param_1,0x3e9,(LPSTR)&local_9ac,9), UVar3 == 0))
      {
        iVar7 = 0;
      }
      else {
        iVar7 = 1;
      }
      pHVar4 = GetDlgItem(param_1,0x3eb);
      pHVar5 = GetDlgItem(param_1,0x3ed);
      BVar6 = IsWindowEnabled(pHVar4);
      if (iVar7 == BVar6) {
        return 1;
      }
      hWnd = GetDlgItem(param_1,1);
      if (iVar7 == 0) {
        EnableWindow(hWnd,1);
        EnableWindow(pHVar5,1);
        SendMessageA(param_1,0x401,1,0);
        SendMessageA(pHVar4,0xf4,0,1);
        SendMessageA(hWnd,0xf4,1,1);
        EnableWindow(pHVar4,0);
        return 1;
      }
      EnableWindow(pHVar4,1);
      SendMessageA(param_1,0x401,0x3eb,0);
      SendMessageA(hWnd,0xf4,0,1);
      SendMessageA(pHVar4,0xf4,1,1);
      EnableWindow(hWnd,0);
      EnableWindow(pHVar5,0);
      return 1;
    }
    if (uVar2 != 2) {
      if (uVar2 != 1) {
        return 1;
      }
      FUN_10002360(param_1,1);
      return 1;
    }
  }
  else if (uVar2 != 0x3ed) {
    if (uVar2 != 0x3ee) {
      return 1;
    }
    GetPurchaseURL(local_800,0x3ff);
    BVar6 = OpenClipboard(param_1);
    if (BVar6 == 0) {
      return 1;
    }
    EmptyClipboard();
    iVar7 = lstrlenA((LPCSTR)local_800);
    hMem = GlobalAlloc(0x2002,iVar7 + 1);
    lpString1 = GlobalLock(hMem);
    lstrcpyA(lpString1,(LPCSTR)local_800);
    GlobalUnlock(hMem);
    SetClipboardData(1,hMem);
    CloseClipboard();
    return 1;
  }
  FUN_10002360(param_1,2);
  return 1;
}



// ========================================================
// Function: FUN_10002a50 @ 10002a50
// Prototype: undefined FUN_10002a50(void)
// ========================================================


void FUN_10002a50(void)

{
  int iVar1;
  byte local_400 [1024];
  
  FUN_100011f0(local_400,0x400);
  if (local_400[0] != 0) {
    iVar1 = FUN_10001080((byte *)"http:",local_400,5);
    if (iVar1 != 0) {
      iVar1 = FUN_10001080((byte *)"https:",local_400,6);
      if (iVar1 != 0) {
        iVar1 = FUN_10001080(&DAT_10004320,local_400,4);
        if (iVar1 != 0) {
          ShellExecuteA((HWND)0x0,(LPCSTR)0x0,(LPCSTR)local_400,(LPCSTR)0x0,(LPCSTR)0x0,1);
          return;
        }
      }
    }
    FUN_10001020((LPCSTR)local_400);
  }
  return;
}



// ========================================================
// Function: FUN_10002af0 @ 10002af0
// Prototype: undefined FUN_10002af0(undefined4 param_1, LPCSTR param_2)
// ========================================================


void __cdecl FUN_10002af0(undefined4 param_1,LPCSTR param_2)

{
  int iVar1;
  int iVar2;
  INT_PTR IVar3;
  CHAR local_400 [1024];
  
  DAT_1000506c = 0;
  lstrcpyA(local_400,param_2);
  iVar1 = lstrlenA(local_400);
  if (0 < iVar1) {
    lstrcatA(local_400,"\n\n");
  }
  iVar1 = lstrlenA(local_400);
  iVar1 = 0x400 - iVar1;
  iVar2 = lstrlenA(local_400);
  LoadStringA(DAT_10005ad4,8,local_400 + iVar2,iVar1);
  if ((0 < DAT_10005024) || (0 < DAT_10005068)) {
    lstrcatA(local_400," ");
    iVar1 = lstrlenA(local_400);
    iVar1 = 0x400 - iVar1;
    iVar2 = lstrlenA(local_400);
    LoadStringA(DAT_10005ad4,0x11,local_400 + iVar2,iVar1);
  }
  IVar3 = DialogBoxParamA(DAT_10005ad4,(LPCSTR)0xcd,(HWND)0x0,FUN_100023a0,(LPARAM)local_400);
  if (IVar3 == 1) {
    DialogBoxParamA(DAT_10005ad4,(LPCSTR)0xce,(HWND)0x0,(DLGPROC)&LAB_100028e0,0);
  }
  return;
}



// ========================================================
// Function: FUN_10002bf0 @ 10002bf0
// Prototype: int FUN_10002bf0(HINSTANCE param_1, HWND param_2)
// ========================================================


int __cdecl FUN_10002bf0(HINSTANCE param_1,HWND param_2)

{
  HWND hWnd;
  BOOL BVar1;
  int local_a20;
  tagMSG local_a1c;
  CHAR local_a00 [512];
  CHAR local_800 [1024];
  byte local_400 [1024];
  
  getTrialString(local_a00);
  DAT_1000506c = 1;
  LoadStringA(param_1,0xd,local_800,0x400);
  lstrcatA(local_800,"\n\n");
  lstrcatA(local_800,local_a00);
  local_a20 = 0;
  hWnd = CreateDialogParamA(param_1,(LPCSTR)0xcf,param_2,FUN_100023a0,(LPARAM)local_800);
  SetWindowLongA(hWnd,8,(LONG)&local_a20);
  ShowWindow(hWnd,5);
  do {
    BVar1 = GetMessageA(&local_a1c,(HWND)0x0,0,0);
    if ((BVar1 == -1) || (BVar1 == 0)) break;
    BVar1 = IsDialogMessageA(hWnd,&local_a1c);
    if (BVar1 == 0) {
      if (hWnd != local_a1c.hwnd) {
        BVar1 = IsChild(hWnd,local_a1c.hwnd);
        if (BVar1 == 0) goto LAB_10002cee;
      }
      TranslateMessage(&local_a1c);
      DispatchMessageA(&local_a1c);
    }
LAB_10002cee:
    if (local_a20 != 0) break;
    BVar1 = IsWindow(hWnd);
  } while (BVar1 != 0);
  if (local_a20 == 1) {
    GetPurchaseURL(local_400,0x3ff);
    FUN_10001020((LPCSTR)local_400);
  }
  if (local_a20 == 2) {
    FUN_10002a50();
  }
  return local_a20;
}



// ========================================================
// Function: FUN_10002d50 @ 10002d50
// Prototype: undefined FUN_10002d50(void)
// ========================================================


void FUN_10002d50(void)

{
  HANDLE hFile;
  int iVar1;
  BOOL BVar2;
  DWORD DVar3;
  _STARTUPINFOA *p_Var4;
  DWORD *lpNumberOfBytesWritten;
  LPOVERLAPPED lpOverlapped;
  DWORD local_57c;
  CHAR local_578 [16];
  _PROCESS_INFORMATION local_568;
  _STARTUPINFOA local_558;
  CHAR local_514 [260];
  CHAR local_410 [260];
  CHAR local_30c [780];
  
  if (DAT_10005ae4 != (LPCVOID)0x0) {
    GetTempPathA(0x30c,local_30c);
    GetTempFileNameA(local_30c,"EXL",0,local_514);
    hFile = CreateFileA(local_514,0x40000000,0,(LPSECURITY_ATTRIBUTES)0x0,2,0x102,(HANDLE)0x0);
    if (hFile != (HANDLE)0xffffffff) {
      lpOverlapped = (LPOVERLAPPED)0x0;
      lpNumberOfBytesWritten = &local_57c;
      local_57c = 0;
      iVar1 = lstrlenA(&DAT_10005178);
      WriteFile(hFile,&DAT_10005178,iVar1 + 1,lpNumberOfBytesWritten,lpOverlapped);
      BVar2 = WriteFile(hFile,DAT_10005ae4,DAT_10005ae8,&local_57c,(LPOVERLAPPED)0x0);
      if (BVar2 == 0) {
        DVar3 = GetLastError();
        wsprintfA(local_578,"0x%08x",DVar3);
        MessageBoxA((HWND)0x0,local_578,"",0);
      }
      CloseHandle(hFile);
      GetModuleFileNameA(DAT_10005ad4,local_410,0x104);
      p_Var4 = &local_558;
      for (iVar1 = 0x11; iVar1 != 0; iVar1 = iVar1 + -1) {
        p_Var4->cb = 0;
        p_Var4 = (_STARTUPINFOA *)&p_Var4->lpReserved;
      }
      local_558.cb = 0x44;
      wsprintfA(local_30c,"rundll32.exe \"%s\",_DoExitPopup@16 %s",local_410,local_514);
      CreateProcessA((LPCSTR)0x0,local_30c,(LPSECURITY_ATTRIBUTES)0x0,(LPSECURITY_ATTRIBUTES)0x0,0,
                     0x200,(LPVOID)0x0,(LPCSTR)0x0,&local_558,&local_568);
      CloseHandle(local_568.hProcess);
    }
  }
  return;
}



// ========================================================
// Function: FUN_10002ed0 @ 10002ed0
// Prototype: undefined FUN_10002ed0(HLOCAL param_1)
// ========================================================


void __cdecl FUN_10002ed0(HLOCAL param_1)

{
  LocalFree(param_1);
  return;
}



// ========================================================
// Function: FUN_10002ee0 @ 10002ee0
// Prototype: undefined FUN_10002ee0(SIZE_T param_1)
// ========================================================


void __cdecl FUN_10002ee0(SIZE_T param_1)

{
  HLOCAL hMem;
  
  hMem = LocalAlloc(0x40,param_1);
  LocalLock(hMem);
  return;
}



// ========================================================
// Function: entry @ 10002f00
// Prototype: undefined4 entry(undefined4 param_1, int param_2)
// ========================================================


undefined4 entry(undefined4 param_1,int param_2)

{
  int iVar1;
  
  if (param_2 == 0) {
    iVar1 = isTrial();
    if (iVar1 != 0) {
      DAT_10005ae0 = 1;
      FUN_10002d50();
      return 1;
    }
  }
  else if (param_2 == 1) {
    DAT_10005ad4 = param_1;
  }
  return 1;
}



// ========================================================
// Function: FUN_10002f40 @ 10002f40
// Prototype: undefined4 FUN_10002f40(HWND param_1, HWND param_2)
// ========================================================


undefined4 FUN_10002f40(HWND param_1,HWND param_2)

{
  HWND hWnd;
  BOOL BVar1;
  
  hWnd = param_1;
  GetWindowThreadProcessId(param_1,(LPDWORD)&param_1);
  if (param_1 == param_2) {
    BVar1 = IsWindowVisible(hWnd);
    if (BVar1 != 0) {
      BVar1 = IsWindowEnabled(hWnd);
      if ((BVar1 != 0) && (DAT_10005ad0 < 0x14)) {
        (&DAT_10005a80)[DAT_10005ad0] = hWnd;
        DAT_10005ad0 = DAT_10005ad0 + 1;
      }
    }
  }
  return 1;
}



// ========================================================
// Function: FUN_10002fa0 @ 10002fa0
// Prototype: undefined FUN_10002fa0(void)
// ========================================================


void FUN_10002fa0(void)

{
  bool bVar1;
  int iVar2;
  DWORD lParam;
  HWND hWnd;
  BOOL BVar3;
  undefined4 *puVar4;
  int *piVar5;
  CHAR local_200 [512];
  
  do {
    do {
      Sleep(60000);
    } while (DAT_10005adc != 0);
    if (DAT_10005ae0 != 0) goto LAB_100030c6;
    iVar2 = DecrementTrial();
  } while (iVar2 != 0);
  lParam = GetCurrentProcessId();
  bVar1 = false;
  DAT_10005ad0 = 0;
  puVar4 = &DAT_10005a80;
  for (iVar2 = 0x14; iVar2 != 0; iVar2 = iVar2 + -1) {
    *puVar4 = 0;
    puVar4 = puVar4 + 1;
  }
  hWnd = GetForegroundWindow();
  EnumWindows(FUN_10002f40,lParam);
  puVar4 = &DAT_10005a80;
  do {
    if ((HWND)*puVar4 != (HWND)0x0) {
      EnableWindow((HWND)*puVar4,0);
      ShowWindow((HWND)*puVar4,0);
    }
    puVar4 = puVar4 + 1;
  } while ((int)puVar4 < 0x10005ad0);
  DAT_10005068 = 0;
  getTrialString(local_200);
  FUN_10002af0(DAT_10005ad4,local_200);
  iVar2 = isTrial();
  piVar5 = &DAT_10005a80;
  if (iVar2 != 0) {
    do {
      if (((HWND)*piVar5 != (HWND)0x0) && (BVar3 = IsWindow((HWND)*piVar5), BVar3 != 0)) {
        PostMessageA((HWND)*piVar5,0x10,0,0);
      }
      piVar5 = piVar5 + 1;
    } while ((int)piVar5 < 0x10005ad0);
    DAT_10005ae4 = 0;
    Sleep(5000);
                    /* WARNING: Subroutine does not return */
    ExitProcess(0);
  }
  do {
    if (((HWND)*piVar5 != (HWND)0x0) && (BVar3 = IsWindow((HWND)*piVar5), BVar3 != 0)) {
      EnableWindow((HWND)*piVar5,1);
      ShowWindow((HWND)*piVar5,8);
      if ((HWND)*piVar5 == hWnd) {
        bVar1 = true;
      }
    }
    piVar5 = piVar5 + 1;
  } while ((int)piVar5 < 0x10005ad0);
  if (bVar1) {
    SetForegroundWindow(hWnd);
    BVar3 = IsIconic(hWnd);
    if (BVar3 != 0) {
      ShowWindow(hWnd,1);
    }
  }
LAB_100030c6:
                    /* WARNING: Subroutine does not return */
  ExitThread(0);
}



// ========================================================
// Function: FUN_10003120 @ 10003120
// Prototype: undefined FUN_10003120(void)
// ========================================================


void FUN_10003120(void)

{
  bool bVar1;
  DWORD lParam;
  HWND hWnd;
  BOOL BVar2;
  int iVar3;
  undefined4 *puVar4;
  int *piVar5;
  CHAR local_200 [512];
  
  do {
    do {
      Sleep(60000);
    } while (DAT_10005adc != 0);
  } while ((DAT_10005ae0 != 0) || (DAT_10005068 = DAT_10005068 + -1, 0 < DAT_10005068));
  lParam = GetCurrentProcessId();
  bVar1 = false;
  DAT_10005ad0 = 0;
  puVar4 = &DAT_10005a80;
  for (iVar3 = 0x14; iVar3 != 0; iVar3 = iVar3 + -1) {
    *puVar4 = 0;
    puVar4 = puVar4 + 1;
  }
  hWnd = GetForegroundWindow();
  EnumWindows(FUN_10002f40,lParam);
  puVar4 = &DAT_10005a80;
  do {
    if ((HWND)*puVar4 != (HWND)0x0) {
      EnableWindow((HWND)*puVar4,0);
      ShowWindow((HWND)*puVar4,0);
    }
    puVar4 = puVar4 + 1;
  } while ((int)puVar4 < 0x10005ad0);
  getTrialString(local_200);
  FUN_10002af0(DAT_10005ad4,local_200);
  iVar3 = isTrial();
  piVar5 = &DAT_10005a80;
  if (iVar3 != 0) {
    do {
      if (((HWND)*piVar5 != (HWND)0x0) && (BVar2 = IsWindow((HWND)*piVar5), BVar2 != 0)) {
        PostMessageA((HWND)*piVar5,0x10,0,0);
      }
      piVar5 = piVar5 + 1;
    } while ((int)piVar5 < 0x10005ad0);
    DAT_10005ae4 = 0;
    Sleep(5000);
                    /* WARNING: Subroutine does not return */
    ExitProcess(0);
  }
  do {
    if (((HWND)*piVar5 != (HWND)0x0) && (BVar2 = IsWindow((HWND)*piVar5), BVar2 != 0)) {
      EnableWindow((HWND)*piVar5,1);
      ShowWindow((HWND)*piVar5,8);
      if (hWnd == (HWND)*piVar5) {
        bVar1 = true;
      }
    }
    piVar5 = piVar5 + 1;
  } while ((int)piVar5 < 0x10005ad0);
  if (bVar1) {
    SetForegroundWindow(hWnd);
    BVar2 = IsIconic(hWnd);
    if (BVar2 != 0) {
      ShowWindow(hWnd,1);
    }
  }
                    /* WARNING: Subroutine does not return */
  ExitThread(0);
}



// ========================================================
// Function: FUN_100032a0 @ 100032a0
// Prototype: undefined FUN_100032a0(void)
// ========================================================


void FUN_100032a0(void)

{
  byte *pbVar1;
  byte *pbVar2;
  
  if (*PTR_s_CHONGCHINGBAK_1000501c != '\0') {
    pbVar2 = PTR_s_CHONGCHINGBAK_1000501c;
    if (*PTR_s_CHONGCHINGBAK_1000501c == '\0') goto LAB_100032bb;
    do {
      do {
        *pbVar2 = *pbVar2 ^ 0x83;
        pbVar1 = pbVar2 + 1;
        pbVar2 = pbVar2 + 1;
      } while (*pbVar1 != 0);
LAB_100032bb:
      pbVar1 = pbVar2 + 1;
      pbVar2 = pbVar2 + 1;
    } while (*pbVar1 != 0);
  }
  return;
}



// ========================================================
// Function: FUN_100032d0 @ 100032d0
// Prototype: undefined4 FUN_100032d0(LPCSTR param_1)
// ========================================================


undefined4 __cdecl FUN_100032d0(LPCSTR param_1)

{
  HANDLE hFindFile;
  _WIN32_FIND_DATAA local_140;
  
  hFindFile = FindFirstFileA(param_1,&local_140);
  if (hFindFile != (HANDLE)0xffffffff) {
    lstrcpyA(param_1,local_140.cFileName);
    FindClose(hFindFile);
    return 1;
  }
  return 0;
}



// ========================================================
// Function: FUN_10003320 @ 10003320
// Prototype: undefined FUN_10003320(HMODULE param_1)
// ========================================================


void __cdecl FUN_10003320(HMODULE param_1)

{
  GetModuleFileNameA(param_1,&DAT_10005178,0x104);
  FUN_100032d0(&DAT_10005178);
  return;
}



// ========================================================
// Function: _DoExitPopup@16 @ 10003350
// Prototype: undefined _DoExitPopup@16(undefined4 param_1, undefined4 param_2, LPCSTR param_3)
// ========================================================


/* WARNING: Function: __chkstk replaced with injection: alloca_probe */

void _DoExitPopup_16(undefined4 param_1,undefined4 param_2,LPCSTR param_3)

{
  LPCSTR pCVar1;
  char cVar2;
  HANDLE hFile;
  int iVar3;
  int iVar4;
  char *lpString;
  DWORD local_1004;
  CHAR local_1000;
  undefined4 uStack_fff;
  CHAR aCStack_ffb [4087];
  undefined4 uStack_4;
  
                    /* 0x3350  2  _DoExitPopup@16 */
  uStack_4 = 0x1000335a;
  hFile = CreateFileA(param_3,0x80000000,0,(LPSECURITY_ATTRIBUTES)0x0,3,0,(HANDLE)0x0);
  if (hFile != (HANDLE)0xffffffff) {
    local_1004 = 0;
    ReadFile(hFile,&local_1000,0x1000,&local_1004,(LPOVERLAPPED)0x0);
    if (0x31 < local_1004) {
      CloseHandle(hFile);
      DeleteFileA(param_3);
      lstrcpyA(&DAT_10005178,&local_1000);
      iVar3 = lstrlenA(&DAT_10005178);
      DAT_10005068 = *(undefined4 *)((int)&uStack_fff + iVar3);
      PTR_s_PRODUCT_10005014 = aCStack_ffb + iVar3;
      PTR_s_TRIAL_10005018 = &DAT_10006000;
      iVar4 = lstrlenA(PTR_s_PRODUCT_10005014);
      pCVar1 = aCStack_ffb + iVar4 + iVar3 + 1;
      PTR_s_GSZLINK_10005010 = pCVar1;
      iVar3 = lstrlenA(pCVar1);
      pCVar1 = pCVar1 + iVar3 + 1;
      DAT_10005008 = 0;
      cVar2 = *pCVar1;
      DAT_10005060 = pCVar1;
      while (cVar2 != '\0') {
        DAT_10005008 = DAT_10005008 + 1;
        iVar3 = lstrlenA(pCVar1);
        pCVar1 = pCVar1 + iVar3 + 1;
        cVar2 = *pCVar1;
      }
      lpString = pCVar1 + 1;
      cVar2 = *lpString;
      PTR_s_CHONGCHINGBAK_1000501c = lpString;
      while (cVar2 != '\0') {
        iVar3 = lstrlenA(lpString);
        lpString = lpString + iVar3 + 1;
        cVar2 = *lpString;
      }
      DAT_10005064 = *(int *)(lpString + 1);
      if ((DAT_10005064 != 0) && (DAT_10005064 != 1)) {
        DAT_10005020 = *(undefined4 *)(lpString + 5);
      }
      FUN_10001f50(0);
      FUN_10002bf0(DAT_10005ad4,(HWND)0x0);
    }
  }
  return;
}



// ========================================================
// Function: DoMessage @ 10003490
// Prototype: undefined DoMessage(HMODULE param_1, int * param_2)
// ========================================================


void DoMessage(HMODULE param_1,int *param_2)

{
  char *pcVar1;
  LPCSTR pCVar2;
  char cVar3;
  uint uVar4;
  HANDLE hObject;
  int iVar5;
  char *pcVar6;
  char *lpString;
  uint *puVar7;
  undefined4 *puVar8;
  uint uVar9;
  code *lpStartAddress;
  DWORD local_204;
  CHAR local_200 [512];
  
  puVar8 = &DAT_10005a80;
                    /* 0x3490  3  DoMessage */
  for (iVar5 = 0x14; iVar5 != 0; iVar5 = iVar5 + -1) {
    *puVar8 = 0;
    puVar8 = puVar8 + 1;
  }
  local_204 = 0;
  FUN_10003320(param_1);
  if (param_2 == (int *)0x0) {
                    /* WARNING: Subroutine does not return */
    ExitProcess(0);
  }
  DAT_10005ae4 = param_2;
  PTR_s_TRIAL_10005018 = &DAT_10006000;
  DAT_10005068 = *param_2;
  PTR_s_PRODUCT_10005014 = (undefined *)(param_2 + 1);
  iVar5 = lstrlenA(PTR_s_PRODUCT_10005014);
  pCVar2 = (LPCSTR)((int)param_2 + iVar5 + 5);
  PTR_s_GSZLINK_10005010 = pCVar2;
  iVar5 = lstrlenA(pCVar2);
  pCVar2 = pCVar2 + iVar5 + 1;
  DAT_10005008 = 0;
  cVar3 = *pCVar2;
  DAT_10005060 = pCVar2;
  while (cVar3 != '\0') {
    DAT_10005008 = DAT_10005008 + 1;
    iVar5 = lstrlenA(pCVar2);
    pCVar2 = pCVar2 + iVar5 + 1;
    cVar3 = *pCVar2;
  }
  lpString = pCVar2 + 1;
  uVar9 = 0;
  cVar3 = *PTR_s_TRIAL_10005018;
  pcVar6 = PTR_s_TRIAL_10005018;
  while (cVar3 != '\0') {
    uVar9 = uVar9 >> 0x18 | uVar9 << 8 | (int)cVar3;
    pcVar1 = pcVar6 + 1;
    pcVar6 = pcVar6 + 1;
    cVar3 = *pcVar1;
  }
  PTR_s_CHONGCHINGBAK_1000501c = lpString;
  FUN_100032a0();
  iVar5 = FUN_10002140();
  if (iVar5 != 0) {
    local_204 = 1;
  }
  cVar3 = *lpString;
  while (cVar3 != '\0') {
    iVar5 = lstrlenA(lpString);
    lpString = lpString + iVar5 + 1;
    cVar3 = *lpString;
  }
  DAT_10005064 = *(int *)(lpString + 1);
  puVar7 = (uint *)(lpString + 5);
  if ((DAT_10005064 != 0) && (DAT_10005064 != 1)) {
    DAT_10005020 = *puVar7;
    puVar7 = (uint *)(lpString + 9);
  }
  DAT_10005ae8 = (int)puVar7 - (int)param_2;
  uVar4 = *puVar7;
  iVar5 = isTrial();
  if (iVar5 != 0) {
    if (local_204 == 0) {
      getTrialString(local_200);
      FUN_10002af0(DAT_10005ad4,local_200);
      if ((DAT_10005064 != 0) && (DAT_10005064 != 2)) goto LAB_1000361b;
      lpStartAddress = FUN_10002fa0;
    }
    else {
      if (DAT_10005068 < 1) {
                    /* WARNING: Subroutine does not return */
        ExitProcess(0);
      }
      lpStartAddress = FUN_10003120;
    }
    hObject = CreateThread((LPSECURITY_ATTRIBUTES)0x0,0,lpStartAddress,(LPVOID)0x0,0,&local_204);
    CloseHandle(hObject);
  }
LAB_1000361b:
  if ((code *)(uVar4 ^ uVar9) != (code *)0x0) {
    (*(code *)(uVar4 ^ uVar9))();
                    /* WARNING: Subroutine does not return */
    ExitProcess(0);
  }
                    /* WARNING: Subroutine does not return */
  ExitProcess(0);
}



// ========================================================
// Function: PauseTrialCountdown @ 10003660
// Prototype: undefined PauseTrialCountdown(undefined4 param_1)
// ========================================================


void __cdecl PauseTrialCountdown(undefined4 param_1)

{
                    /* 0x3660  6  PauseTrialCountdown */
  DAT_10005adc = param_1;
  return;
}



// ========================================================
// Function: FUN_10003670 @ 10003670
// Prototype: undefined FUN_10003670(void)
// ========================================================


void FUN_10003670(void)

{
  undefined1 local_4 [4];
  
  InternetGetConnectedState(local_4,0);
  return;
}



// ========================================================
// Function: FUN_10003680 @ 10003680
// Prototype: undefined FUN_10003680(undefined4 * param_1)
// ========================================================


void __fastcall FUN_10003680(undefined4 *param_1)

{
  FUN_10002ed0((HLOCAL)*param_1);
  FUN_10002ed0((HLOCAL)param_1[1]);
  FUN_10002ed0((HLOCAL)param_1[2]);
  FUN_10002ed0((HLOCAL)param_1[3]);
  return;
}



// ========================================================
// Function: FUN_100036b0 @ 100036b0
// Prototype: undefined FUN_100036b0(undefined4 param_1)
// ========================================================


void __thiscall FUN_100036b0(void *this,undefined4 param_1)

{
  int iVar1;
  LPSTR pCVar2;
  undefined4 local_3c;
  LPCSTR local_38;
  int local_34;
  undefined4 local_30;
  LPCSTR local_2c;
  int local_28;
  ushort local_24;
  undefined4 local_20;
  undefined4 local_1c;
  undefined4 local_18;
  undefined4 local_14;
  LPCSTR local_10;
  int local_c;
  LPCSTR local_8;
  int local_4;
  
  FUN_10002ed0(*(HLOCAL *)this);
  FUN_10002ed0(*(HLOCAL *)((int)this + 4));
  FUN_10002ed0(*(HLOCAL *)((int)this + 8));
  FUN_10002ed0(*(HLOCAL *)((int)this + 0xc));
  *(undefined4 *)this = 0;
  *(undefined4 *)((int)this + 4) = 0;
  *(undefined4 *)((int)this + 8) = 0;
  *(undefined4 *)((int)this + 0xc) = 0;
  local_3c = 0x3c;
  local_38 = (LPCSTR)0x0;
  local_34 = 1;
  local_30 = 0xffffffff;
  local_2c = (LPCSTR)0x0;
  local_28 = 1;
  local_24 = 0;
  local_20 = 0;
  local_1c = 0;
  local_18 = 0;
  local_14 = 0;
  local_10 = (LPCSTR)0x0;
  local_c = 1;
  local_8 = (LPCSTR)0x0;
  local_4 = 1;
  iVar1 = InternetCrackUrlA(param_1,0,0,&local_3c);
  if (iVar1 == 0) {
    *(undefined4 *)((int)this + 0x14) = 0;
    return;
  }
  pCVar2 = (LPSTR)FUN_10002ee0(local_34 + 1);
  *(LPSTR *)this = pCVar2;
  lstrcpynA(pCVar2,local_38,local_34 + 1);
  *(uint *)((int)this + 0x10) = (uint)local_24;
  pCVar2 = (LPSTR)FUN_10002ee0(local_28 + 1);
  *(LPSTR *)((int)this + 4) = pCVar2;
  lstrcpynA(pCVar2,local_2c,local_28 + 1);
  pCVar2 = (LPSTR)FUN_10002ee0(local_4 + 1 + local_c);
  *(LPSTR *)((int)this + 8) = pCVar2;
  lstrcpynA(pCVar2,local_10,local_c + 1);
  lstrcatA(*(LPSTR *)((int)this + 8),local_8);
  *(undefined4 *)((int)this + 0x14) = 1;
  return;
}



// ========================================================
// Function: FUN_100037f0 @ 100037f0
// Prototype: undefined4 FUN_100037f0(int param_1)
// ========================================================


undefined4 __fastcall FUN_100037f0(int param_1)

{
  return *(undefined4 *)(param_1 + 8);
}



// ========================================================
// Function: FUN_10003800 @ 10003800
// Prototype: undefined4 FUN_10003800(int param_1)
// ========================================================


undefined4 __fastcall FUN_10003800(int param_1)

{
  return *(undefined4 *)(param_1 + 4);
}



// ========================================================
// Function: FUN_10003810 @ 10003810
// Prototype: undefined4 FUN_10003810(int param_1)
// ========================================================


undefined4 __fastcall FUN_10003810(int param_1)

{
  return *(undefined4 *)(param_1 + 0x10);
}



// ========================================================
// Function: FUN_10003820 @ 10003820
// Prototype: undefined4 * FUN_10003820(undefined4 * param_1)
// ========================================================


undefined4 * __thiscall FUN_10003820(void *this,undefined4 *param_1)

{
  int iVar1;
  LPSTR pCVar2;
  
  iVar1 = lstrlenA((LPCSTR)param_1[2]);
  pCVar2 = (LPSTR)FUN_10002ee0(iVar1 + 1);
  *(LPSTR *)((int)this + 8) = pCVar2;
  lstrcpyA(pCVar2,(LPCSTR)param_1[2]);
  iVar1 = lstrlenA((LPCSTR)param_1[1]);
  pCVar2 = (LPSTR)FUN_10002ee0(iVar1 + 1);
  *(LPSTR *)((int)this + 4) = pCVar2;
  lstrcpyA(pCVar2,(LPCSTR)param_1[1]);
  iVar1 = lstrlenA((LPCSTR)*param_1);
  pCVar2 = (LPSTR)FUN_10002ee0(iVar1 + 1);
  *(LPSTR *)this = pCVar2;
  lstrcpyA(pCVar2,(LPCSTR)*param_1);
  FUN_10002ed0(*(HLOCAL *)((int)this + 0xc));
  *(undefined4 *)((int)this + 0xc) = 0;
  *(undefined4 *)((int)this + 0x10) = param_1[4];
  *(undefined4 *)((int)this + 0x14) = param_1[5];
  return this;
}



// ========================================================
// Function: FUN_100038b0 @ 100038b0
// Prototype: undefined FUN_100038b0(undefined4 * param_1)
// ========================================================


void __fastcall FUN_100038b0(undefined4 *param_1)

{
  param_1[1] = 1;
  *param_1 = &PTR_LAB_10004374;
  param_1[2] = 0;
  param_1[4] = 0;
  param_1[3] = 0;
  return;
}



// ========================================================
// Function: FUN_100038d0 @ 100038d0
// Prototype: bool FUN_100038d0(int param_1)
// ========================================================


bool __thiscall FUN_100038d0(void *this,int param_1)

{
  int iVar1;
  undefined4 uVar2;
  undefined4 uVar3;
  int iVar4;
  int extraout_ECX;
  undefined4 extraout_EDX;
  undefined4 extraout_EDX_00;
  undefined4 uVar5;
  undefined4 uVar6;
  undefined *puVar7;
  undefined4 uVar8;
  undefined4 uVar9;
  undefined4 uVar10;
  void *local_4;
  
  local_4 = this;
  iVar1 = InternetOpenA("GAMEHOUSE.NET.URL",0,0,0,0);
  iVar4 = param_1;
  *(int *)((int)this + 8) = iVar1;
  if (iVar1 != 0) {
    uVar10 = 1;
    uVar9 = 0;
    uVar8 = 3;
    uVar6 = 0;
    uVar5 = 0;
    uVar2 = FUN_10003810(param_1);
    uVar3 = FUN_10003800(extraout_ECX);
    iVar1 = InternetConnectA(extraout_EDX,uVar3,uVar2,uVar5,uVar6,uVar8,uVar9,uVar10);
    *(int *)((int)this + 0xc) = iVar1;
    if (iVar1 != 0) {
      uVar8 = 1;
      uVar6 = 0x84080300;
      uVar5 = 0;
      puVar7 = &DAT_1000438c;
      uVar3 = 0;
      uVar2 = FUN_100037f0(iVar4);
      iVar4 = HttpOpenRequestA(extraout_EDX_00,&DAT_10004388,uVar2,uVar3,puVar7,uVar5,uVar6,uVar8);
      *(int *)((int)this + 0x10) = iVar4;
      if (iVar4 != 0) {
        iVar4 = HttpSendRequestA(iVar4,0,0,0,0);
        uVar2 = *(undefined4 *)((int)this + 0x10);
        if (iVar4 != 0) {
          param_1 = 4;
          HttpQueryInfoA(uVar2,0x20000013,&local_4,&param_1,0);
          if (local_4 == (void *)0xc8) goto LAB_100039a1;
          uVar2 = *(undefined4 *)((int)this + 0x10);
        }
        InternetCloseHandle(uVar2);
        *(undefined4 *)((int)this + 0x10) = 0;
      }
    }
  }
LAB_100039a1:
  return *(int *)((int)this + 0x10) != 0;
}



// ========================================================
// Function: FUN_100039f0 @ 100039f0
// Prototype: undefined FUN_100039f0(int param_1)
// ========================================================


void __fastcall FUN_100039f0(int param_1)

{
  if (*(int *)(param_1 + 0x10) != 0) {
    InternetCloseHandle(*(int *)(param_1 + 0x10));
    *(undefined4 *)(param_1 + 0x10) = 0;
  }
  if (*(int *)(param_1 + 0xc) != 0) {
    InternetCloseHandle(*(int *)(param_1 + 0xc));
    *(undefined4 *)(param_1 + 0xc) = 0;
  }
  if (*(int *)(param_1 + 8) != 0) {
    InternetCloseHandle(*(int *)(param_1 + 8));
    *(undefined4 *)(param_1 + 8) = 0;
  }
  return;
}



// ========================================================
// Function: FUN_10003ad0 @ 10003ad0
// Prototype: int FUN_10003ad0(undefined4 * param_1)
// ========================================================


int __thiscall FUN_10003ad0(void *this,undefined4 *param_1)

{
  int iVar1;
  undefined4 *puVar2;
  undefined4 *puVar3;
  
  puVar2 = param_1;
  puVar3 = (undefined4 *)((int)this + 4);
  for (iVar1 = 6; iVar1 != 0; iVar1 = iVar1 + -1) {
    *puVar3 = *puVar2;
    puVar2 = puVar2 + 1;
    puVar3 = puVar3 + 1;
  }
  FUN_10003820((undefined4 *)((int)this + 4),param_1);
  *(undefined4 *)((int)this + 0x1c) = 0;
  return (int)this;
}



// ========================================================
// Function: FUN_10003b00 @ 10003b00
// Prototype: undefined FUN_10003b00(int param_1)
// ========================================================


void __fastcall FUN_10003b00(int param_1)

{
  HLOCAL pvVar1;
  LONG LVar2;
  
  pvVar1 = *(HLOCAL *)(param_1 + 0x1c);
  if (pvVar1 != (HLOCAL)0x0) {
    LVar2 = InterlockedDecrement((LONG *)((int)pvVar1 + 4));
    if (LVar2 == 0) {
      FUN_10002ed0(pvVar1);
    }
  }
  FUN_10003680((undefined4 *)(param_1 + 4));
  return;
}



// ========================================================
// Function: FUN_10003b30 @ 10003b30
// Prototype: undefined4 FUN_10003b30(int param_1)
// ========================================================


undefined4 __fastcall FUN_10003b30(int param_1)

{
  HLOCAL pvVar1;
  undefined4 *puVar2;
  void *this;
  LONG LVar3;
  
  if (*(int *)(param_1 + 0x1c) == 0) {
    puVar2 = (undefined4 *)FUN_10002ee0(0x14);
    if (puVar2 == (undefined4 *)0x0) {
      this = (void *)0x0;
    }
    else {
      this = (void *)FUN_100038b0(puVar2);
    }
    *(void **)(param_1 + 0x1c) = this;
    FUN_100038d0(this,param_1 + 4);
    if ((*(int **)(param_1 + 0x1c))[4] == 0) {
      (**(code **)(**(int **)(param_1 + 0x1c) + 8))();
      pvVar1 = *(HLOCAL *)(param_1 + 0x1c);
      LVar3 = InterlockedDecrement((LONG *)((int)pvVar1 + 4));
      if (LVar3 == 0) {
        FUN_10002ed0(pvVar1);
      }
      *(undefined4 *)(param_1 + 0x1c) = 0;
      return 0;
    }
  }
  return 1;
}



// ========================================================
// Function: FUN_10003ba0 @ 10003ba0
// Prototype: int FUN_10003ba0(int param_1)
// ========================================================


int __fastcall FUN_10003ba0(int param_1)

{
  int iVar1;
  int iVar2;
  
  iVar1 = FUN_10003b30(param_1);
  iVar2 = *(int *)(param_1 + 0x1c);
  if (iVar1 != 0) {
    InterlockedIncrement((LONG *)(iVar2 + 4));
    iVar2 = *(int *)(param_1 + 0x1c);
  }
  return iVar2;
}



// ========================================================
// Function: FUN_10003bc0 @ 10003bc0
// Prototype: undefined4 * FUN_10003bc0(undefined4 param_1)
// ========================================================


undefined4 * __thiscall FUN_10003bc0(void *this,undefined4 param_1)

{
  *(undefined4 *)((int)this + 0x14) = 0;
  *(undefined4 *)this = 0;
  *(undefined4 *)((int)this + 4) = 0;
  *(undefined4 *)((int)this + 8) = 0;
  *(undefined4 *)((int)this + 0xc) = 0;
  FUN_100036b0(this,param_1);
  return this;
}



// ========================================================
// Function: FUN_10003bf0 @ 10003bf0
// Prototype: int FUN_10003bf0(undefined4 * param_1)
// ========================================================


int __fastcall FUN_10003bf0(undefined4 *param_1)

{
  void *this;
  int iVar1;
  
  if (param_1[5] != 0) {
    this = (void *)FUN_10002ee0(0x20);
    if (this != (void *)0x0) {
      iVar1 = FUN_10003ad0(this,param_1);
      return iVar1;
    }
  }
  return 0;
}



// ========================================================
// Function: __alldiv @ 10003c20
// Prototype: undefined8 __alldiv(uint param_1, uint param_2, uint param_3, uint param_4)
// ========================================================


/* Library Function - Single Match
    __alldiv
   
   Library: Visual Studio */

undefined8 __alldiv(uint param_1,uint param_2,uint param_3,uint param_4)

{
  ulonglong uVar1;
  longlong lVar2;
  uint uVar3;
  int iVar4;
  uint uVar5;
  uint uVar6;
  uint uVar7;
  uint uVar8;
  bool bVar10;
  char cVar11;
  uint uVar9;
  
  cVar11 = (int)param_2 < 0;
  if ((bool)cVar11) {
    bVar10 = param_1 != 0;
    param_1 = -param_1;
    param_2 = -(uint)bVar10 - param_2;
  }
  if ((int)param_4 < 0) {
    cVar11 = cVar11 + '\x01';
    bVar10 = param_3 != 0;
    param_3 = -param_3;
    param_4 = -(uint)bVar10 - param_4;
  }
  uVar7 = param_1;
  uVar3 = param_3;
  uVar5 = param_2;
  uVar9 = param_4;
  if (param_4 == 0) {
    uVar3 = param_2 / param_3;
    iVar4 = (int)(((ulonglong)param_2 % (ulonglong)param_3 << 0x20 | (ulonglong)param_1) /
                 (ulonglong)param_3);
  }
  else {
    do {
      uVar8 = uVar9 >> 1;
      uVar3 = (uint)(CONCAT14((uVar9 & 1) != 0,uVar3) >> 1);
      uVar6 = uVar5 >> 1;
      uVar7 = (uint)(CONCAT14((uVar5 & 1) != 0,uVar7) >> 1);
      uVar5 = uVar6;
      uVar9 = uVar8;
    } while (uVar8 != 0);
    uVar1 = CONCAT44(uVar6,uVar7) / (ulonglong)uVar3;
    iVar4 = (int)uVar1;
    lVar2 = (ulonglong)param_3 * (uVar1 & 0xffffffff);
    uVar3 = (uint)((ulonglong)lVar2 >> 0x20);
    uVar7 = uVar3 + iVar4 * param_4;
    if (((CARRY4(uVar3,iVar4 * param_4)) || (param_2 < uVar7)) ||
       ((param_2 <= uVar7 && (param_1 < (uint)lVar2)))) {
      iVar4 = iVar4 + -1;
    }
    uVar3 = 0;
  }
  if (cVar11 == '\x01') {
    bVar10 = iVar4 != 0;
    iVar4 = -iVar4;
    uVar3 = -(uint)bVar10 - uVar3;
  }
  return CONCAT44(uVar3,iVar4);
}



// ========================================================
// Function: __chkstk @ 10003cd0
// Prototype: undefined __chkstk(void)
// ========================================================


/* WARNING: This is an inlined function */
/* WARNING: Unable to track spacebase fully for stack */
/* Library Function - Single Match
    __chkstk
   
   Libraries: Visual Studio 2003 Debug, Visual Studio 2003 Release */

void __chkstk(void)

{
  uint in_EAX;
  undefined1 *puVar1;
  undefined4 unaff_retaddr;
  
  if (in_EAX < 0x1000) {
    *(undefined4 *)(&stack0x00000000 + -in_EAX) = unaff_retaddr;
    return;
  }
  puVar1 = &stack0x00000004;
  do {
    puVar1 = puVar1 + -0x1000;
    in_EAX = in_EAX - 0x1000;
  } while (0xfff < in_EAX);
  *(undefined4 *)(puVar1 + (-4 - in_EAX)) = unaff_retaddr;
  return;
}



