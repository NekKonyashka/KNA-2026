.586P
.model flat, stdcall
option casemap:none
includelib kernel32.lib
includelib KNALib.lib

ExitProcess PROTO :DWORD
power PROTO :DWORD, :DWORD
extent PROTO :DWORD
outnum PROTO :DWORD
outtxt PROTO :DWORD
inpnum PROTO
inptxt PROTO :DWORD
copytxt PROTO :DWORD, :DWORD
rterror PROTO :DWORD

.stack 4096

.const
lit13 BYTE " ", 248, 242, 0
lit16 BYTE 196, 235, 232, 237, 224, " ", 242, 229
	BYTE 234, 241, 242, 224, " - ", 0
lit20 BYTE 207, 238, 241, 235, 229, 228, 237, 232
	BYTE 233, " ", 231, 224, 236, 229, 240, 0
lit27 BYTE 215, 232, 241, 235, 238, " ", 231, 224
	BYTE 236, 229, 240, 238, 226, " - ", 0
lit28 BYTE 210, 229, 234, 243, 249, 232, 233, " "
	BYTE 239, 235, 224, 237, " - ", 0
lit32 BYTE 194, 226, 229, 228, 232, 242, 229, " "
	BYTE 232, 236, 255, ": ", 0
lit33 BYTE 206, 242, 247, 184, 242, " ", 34, 196
	BYTE 224, 242, 247, 232, 234, "-1", 34, 0
lit35 BYTE 194, 226, 229, 228, 232, 242, 229, " "
	BYTE 231, 224, 236, 229, 240, ":", 9, 0
lit39 BYTE 200, 242, 238, 227, 238, ":", 0
lit40 BYTE 209, 240, 229, 228, 237, 229, 229, ":"
	BYTE 0
lit41 BYTE 196, 229, 244, 232, 246, 232, 242, ":"
	BYTE 0
lit42 BYTE 209, 243, 236, 236, 224, " ", 246, 232
	BYTE 244, 240, " ", 232, 242, 238, 227, 238
	BYTE 226, 238, 233, " ", 241, 243, 236, 236
	BYTE 251, " ", 231, 224, 236, 229, 240, 238
	BYTE 226, ":", 0
lit43 BYTE 202, 238, 236, 225, 232, 237, 224, 246
	BYTE 232, 233, ":", 0
lit45 BYTE 226, 251, 226, 238, 228, " ", 255, 247
	BYTE 229, 229, 234, 0

.data
	v7_s DWORD 0
	v9_t DWORD 0
	lc40 DWORD 0
	li40 DWORD 0
	v15_name BYTE 256 dup(0)
	v22_owner BYTE 256 dup(0)
	v23_n DWORD 0
	v25_plan DWORD 0
	v29_x DWORD 0
	v30_total DWORD 0
	v31_peak WORD 0
	lc188 DWORD 0
	v34_k DWORD 0
	v37_avg DWORD 0
	v38_deficit DWORD 0
	cb306 BYTE 256 dup(0)
	lc314 DWORD 0
	v46_row DWORD 0
	lc319 DWORD 0
	v47_col DWORD 0

.code

fn_average PROC
	push ebp
	mov ebp, esp
	push dword ptr [ebp+8]
	push dword ptr [ebp+12]
	pop ebx
	pop eax
	test ebx, ebx
	jnz L0
	push 900
	call rterror
L0:
	cmp ebx, -1
	jne L1
	neg eax
	jmp L2
L1:
	cdq
	idiv ebx
L2:
	push eax
	pop eax
	mov esp, ebp
	pop ebp
	ret 8
fn_average ENDP

fn_checksum PROC
	push ebp
	mov ebp, esp
	push 0
	pop dword ptr v7_s
	push dword ptr [ebp+8]
	pop dword ptr v9_t
	push 6
	pop dword ptr lc40
	mov dword ptr li40, 0
L3:
	mov eax, dword ptr li40
	cmp eax, dword ptr lc40
	jge L4
	push dword ptr v7_s
	push dword ptr v9_t
	push 10
	pop ebx
	pop eax
	test ebx, ebx
	jnz L5
	push 900
	call rterror
L5:
	cmp ebx, -1
	jne L6
	xor eax, eax
	jmp L7
L6:
	cdq
	idiv ebx
	mov eax, edx
L7:
	push eax
	pop ebx
	pop eax
	add eax, ebx
	push eax
	pop dword ptr v7_s
	push dword ptr v9_t
	push 10
	pop ebx
	pop eax
	test ebx, ebx
	jnz L8
	push 900
	call rterror
L8:
	cmp ebx, -1
	jne L9
	neg eax
	jmp L10
L9:
	cdq
	idiv ebx
L10:
	push eax
	pop dword ptr v9_t
	inc dword ptr li40
	jmp L3
L4:
	push dword ptr v7_s
	pop eax
	mov esp, ebp
	pop ebp
	ret 4
fn_checksum ENDP

fn_unit PROC
	push ebp
	mov ebp, esp
	push offset lit13
	push dword ptr [ebp+8]
	call copytxt
	mov eax, dword ptr [ebp+8]
	mov esp, ebp
	pop ebp
	ret 4
fn_unit ENDP

fn_title PROC
	push ebp
	mov ebp, esp
	push dword ptr [ebp+8]
	lea eax, v15_name
	push eax
	call copytxt
	lea eax, v15_name
	push eax
	call outtxt
	push offset lit16
	call outtxt
	lea eax, v15_name
	push eax
	call extent
	push eax
	call outnum
	mov esp, ebp
	pop ebp
	ret 4
fn_title ENDP

fn_pause PROC
	push ebp
	mov ebp, esp
	mov esp, ebp
	pop ebp
	ret 0
fn_pause ENDP

fn_mark PROC
	push ebp
	mov ebp, esp
	push offset lit20
	call outtxt
	movsx eax, word ptr [ebp+8]
	push eax
	pop eax
	mov esp, ebp
	pop ebp
	ret 4
fn_mark ENDP

main PROC
	push ebp
	mov ebp, esp
	mov byte ptr v22_owner, 0
	push 5
	pop dword ptr v23_n
	push dword ptr v23_n
	push 20
	pop ebx
	pop eax
	imul eax, ebx
	push eax
	pop dword ptr v25_plan
	push offset lit27
	call outtxt
	push dword ptr v23_n
	call outnum
	push offset lit28
	call outtxt
	push dword ptr v25_plan
	call outnum
	mov dword ptr v29_x, 0
	push 0
	pop dword ptr v30_total
	push 0
	pop eax
	mov word ptr v31_peak, ax
	push offset lit32
	call outtxt
	lea eax, v22_owner
	push eax
	call inptxt
	; block call, line 46
	push offset lit33
	call fn_title
	; block call, line 47
	lea eax, v22_owner
	push eax
	call fn_title
	push dword ptr v23_n
	pop dword ptr lc188
	mov dword ptr v34_k, 0
L11:
	mov eax, dword ptr v34_k
	cmp eax, dword ptr lc188
	jge L12
	push offset lit35
	call outtxt
	call inpnum
	mov dword ptr v29_x, eax
	push dword ptr v30_total
	push dword ptr v29_x
	pop ebx
	pop eax
	add eax, ebx
	push eax
	pop dword ptr v30_total
	push dword ptr v29_x
	pop eax
	movsx eax, ax
	push eax
	pop eax
	mov word ptr v31_peak, ax
	; block call, line 53
	call fn_pause
	push dword ptr v34_k
	push 1
	pop ebx
	pop eax
	add eax, ebx
	push eax
	call outnum
	inc dword ptr v34_k
	jmp L11
L12:
	push dword ptr v30_total
	push dword ptr v23_n
	mov eax, dword ptr [esp]
	mov ebx, dword ptr [esp+4]
	mov dword ptr [esp], ebx
	mov dword ptr [esp+4], eax
	call fn_average
	push eax
	pop dword ptr v37_avg
	push dword ptr v30_total
	pop eax
	neg eax
	push eax
	push dword ptr v25_plan
	pop ebx
	pop eax
	add eax, ebx
	push eax
	pop dword ptr v38_deficit
	push offset lit39
	call outtxt
	push dword ptr v30_total
	call outnum
	push offset lit40
	call outtxt
	push dword ptr v37_avg
	call outnum
	push offset lit41
	call outtxt
	push dword ptr v38_deficit
	call outnum
	push offset lit42
	call outtxt
	push dword ptr v30_total
	call fn_checksum
	push eax
	call outnum
	push offset lit43
	call outtxt
	push 2
	push dword ptr v23_n
	mov eax, dword ptr [esp]
	mov ebx, dword ptr [esp+4]
	mov dword ptr [esp], ebx
	mov dword ptr [esp+4], eax
	call power
	push eax
	call outnum
	movsx eax, word ptr v31_peak
	push eax
	call fn_mark
	push eax
	call outnum
	lea eax, cb306
	push eax
	call fn_unit
	push eax
	call outtxt
	push offset lit45
	call outtxt
	push 2
	pop dword ptr lc314
	mov dword ptr v46_row, 0
L13:
	mov eax, dword ptr v46_row
	cmp eax, dword ptr lc314
	jge L14
	push 2
	pop dword ptr lc319
	mov dword ptr v47_col, 0
L15:
	mov eax, dword ptr v47_col
	cmp eax, dword ptr lc319
	jge L16
	push dword ptr v46_row
	push 10
	pop ebx
	pop eax
	imul eax, ebx
	push eax
	push dword ptr v47_col
	pop ebx
	pop eax
	add eax, ebx
	push eax
	call outnum
	inc dword ptr v47_col
	jmp L15
L16:
	inc dword ptr v46_row
	jmp L13
L14:
	push 0
	call ExitProcess
main ENDP

END main
