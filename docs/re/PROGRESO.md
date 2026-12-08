# Avance de las funciones

Generado con `python tools/re/progress.py --write`; no editar a mano.
Descubierta = con nombre en `config/symbols/`. Escrita = reescrita a mano en `src/overrides/` (no implica verificada).
El total es aproximado (mapa de Ghidra).
Enganchadas (config/overrides.txt): 468. Probadas en el juego (config/overrides_tested.txt): 22 de 75 escritas.

| Zona | Total | Descubiertas | Escritas a mano |
|---|---|---|---|
| Juego | 10786 | 83 (0.77 %) | 75 (0.70 %) |
| Pantalla de idiomas | 41 | 41 (100.00 %) | 41 (100.00 %) |

Reparto de `tools/re/triage.py` (por instrucciones; detalle en `TRIAGE.csv`):

| Clase | Funciones |
|---|---|
| estandar | 4922 |
| biblioteca | 3455 |
| trivial | 1408 |
| vectorial | 1001 |
| total | 10786 |

| Direccion | Nombre | Confianza | Escrita | Probada en el juego |
|---|---|---|---|---|
| 0x00101F50 | CallFnPtrTable | alta | no | no |
| 0x00102800 | RunFnPtrTable | alta | no | no |
| 0x00135B00 | maybe_FrameEndWait | baja | no | no |
| 0x002B5720 | SetLanguage | alta | si | si |
| 0x002B5730 | maybe_SetVoice | media | no | no |
| 0x003136F0 | maybe_Vif1ChannelReset | baja | no | no |
| 0x00315040 | maybe_StartStream | media | si | no |
| 0x00315100 | maybe_CreateStreamManager | media | si | si |
| 0x00315190 | maybe_DestroyStreamManager | media | si | no |
| 0x00315240 | maybe_ConstructStreamManager | media | si | si |
| 0x00315300 | maybe_CallEachElement | media | si | no |
| 0x00315540 | maybe_DestroyElementList | media | si | no |
| 0x003155C0 | maybe_ConstructElementList | media | si | no |
| 0x00315610 | maybe_DrawIfPresent | media | si | no |
| 0x00315820 | maybe_IsStreamIdle | media | si | no |
| 0x00315890 | maybe_HasNoPendingRequests | media | si | no |
| 0x003158A0 | maybe_QueueStreamRequest | media | si | no |
| 0x00315AC0 | maybe_SetStreamPause | media | si | no |
| 0x00315DD0 | maybe_OpenStream | media | si | no |
| 0x00315E70 | maybe_GetStreamBufferSize | media | si | no |
| 0x00315E80 | maybe_DestroyStream | media | si | no |
| 0x00315F20 | maybe_ConstructStream | media | si | no |
| 0x00315FF0 | maybe_DestroyCursorObject | media | si | no |
| 0x00316040 | maybe_ConstructCursorObject | media | si | no |
| 0x0031EBF0 | Thunk_to_0031E630 | alta | no | no |
| 0x003433B0 | maybe_FlareDraw | media | no | no |
| 0x00344370 | Thunk_to_003433B0 | alta | no | no |
| 0x00353080 | maybe_EmptyMethod2 | media | si | no |
| 0x00353090 | maybe_CreateChildInHeap5 | media | si | no |
| 0x003530E0 | maybe_ConstructGlowTask | media | si | no |
| 0x00353170 | maybe_DestroyGlowTask | media | si | no |
| 0x00353270 | maybe_AnimateGlow | media | si | si |
| 0x00353300 | maybe_ShowHighlight | media | si | si |
| 0x00353460 | maybe_Nothing | media | si | si |
| 0x00353470 | maybe_CreateInHeap | media | si | si |
| 0x003534C0 | maybe_ConstructTask | media | si | si |
| 0x00353550 | maybe_FinishIfDone | media | si | si |
| 0x003535B0 | maybe_WaitThenState4 | media | si | si |
| 0x00353640 | maybe_GetChild | media | si | si |
| 0x00353650 | maybe_UpdateByState | media | si | si |
| 0x00353720 | maybe_QueryChild | media | si | no |
| 0x00353760 | maybe_SetState3 | media | si | si |
| 0x00353770 | maybe_StartState1 | media | si | si |
| 0x003537A0 | maybe_ReleaseChildren | media | si | si |
| 0x00353840 | maybe_BuildChildScreen | media | si | no |
| 0x003539C0 | maybe_DestroyLanguageScreen | media | si | no |
| 0x00353AD0 | maybe_UpdateTwoTaskScreen | media | si | no |
| 0x00353D90 | maybe_ResetLanguageScreen | media | si | no |
| 0x00353DA0 | maybe_ConstructLanguageScreen | media | si | no |
| 0x00353E70 | maybe_LanguageScreenUpdate | media | si | si |
| 0x00354530 | maybe_BobSelectedCell | media | si | no |
| 0x00354740 | maybe_MoveColumn | media | si | no |
| 0x00354C10 | maybe_ArrangeColumns | media | si | no |
| 0x00355240 | maybe_BobSelectedRow | media | si | no |
| 0x003553A0 | maybe_MoveRow | media | si | si |
| 0x00355780 | maybe_LanguageScreenLayout | media | si | si |
| 0x00355C80 | maybe_LanguageScreenBuild | media | si | si |
| 0x00356340 | maybe_ReleaseLanguageAssets | media | si | si |
| 0x00356450 | maybe_DestroyMenu | media | si | si |
| 0x003564D0 | maybe_ConstructMenu | media | si | si |
| 0x003565F0 | maybe_DrawMenu | media | si | no |
| 0x00356770 | maybe_ReleaseMenuMembers | media | si | no |
| 0x00356880 | maybe_CreateMenuResources | media | si | no |
| 0x00356B40 | maybe_AdvanceChildMenu | media | si | no |
| 0x00356CC0 | maybe_CloseChildMenu | media | si | no |
| 0x00356E20 | maybe_ChildFlagOrOne | media | si | no |
| 0x00356E40 | maybe_AttachNewNode | media | si | no |
| 0x00356F10 | maybe_OpenChildMenu | media | si | no |
| 0x003572C0 | maybe_DiscardChildMenu | media | si | no |
| 0x00357330 | maybe_MarkChildMenu | media | si | no |
| 0x003577C0 | maybe_ForwardToMember_3577C0 | media | si | no |
| 0x003577F0 | maybe_ForwardToMember_3577F0 | media | si | no |
| 0x00357820 | maybe_ForwardToMember_357820 | media | si | no |
| 0x00357850 | maybe_ForwardToMember_357850 | media | si | no |
| 0x00357880 | maybe_ForwardToMember_357880 | media | si | no |
| 0x003578B0 | maybe_DestroyNode_3578B0 | media | si | no |
| 0x00357920 | maybe_DestroyNode_357920 | media | si | no |
| 0x00357990 | maybe_DestroyNode_357990 | media | si | no |
| 0x00357A00 | maybe_DestroyNode_357A00 | media | si | no |
| 0x00357A70 | maybe_DestroyNode_357A70 | media | si | no |
| 0x00357DB0 | maybe_ReleaseHeldObject | media | si | no |
| 0x00357DF0 | maybe_ResetRecord | media | si | no |
| 0x00357E00 | maybe_ConstructHolderTask | media | si | no |
