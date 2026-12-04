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

.code

; ---- block ----
fn__xF4_xF3_xED_xEA_xF6_xE8_xFF PROC
	push ebp
	mov ebp, esp
	sub esp, 12
	mov dword ptr [ebp-4], 0
	push dword ptr [ebp+8]
	push 1
	pop ebx
	pop eax
	add eax, ebx
	push eax
	pop dword ptr [ebp-8]
	mov dword ptr [ebp-12], 0
L0:
	mov eax, dword ptr [ebp-12]
	cmp eax, dword ptr [ebp-8]
	jge L1
	push dword ptr [ebp-4]
	push dword ptr [ebp-12]
	pop ebx
	pop eax
	add eax, ebx
	push eax
	pop dword ptr [ebp-4]
	inc dword ptr [ebp-12]
	jmp L0
L1:
	push dword ptr [ebp-4]
	pop eax
	mov esp, ebp
	pop ebp
	ret 4
fn__xF4_xF3_xED_xEA_xF6_xE8_xFF ENDP

; ---- main ----
main PROC
	push ebp
	mov ebp, esp
	sub esp, 256
	mov byte ptr [ebp-256], 0
	lea eax, [ebp-256]
	push eax
	call inptxt
	lea eax, [ebp-256]
	push eax
	call outtxt
	push 2
	push 0
	mov eax, dword ptr [esp]
	mov ebx, dword ptr [esp+4]
	mov dword ptr [esp], ebx
	mov dword ptr [esp+4], eax
	call power
	push eax
	push 3
	push 3
	mov eax, dword ptr [esp]
	mov ebx, dword ptr [esp+4]
	mov dword ptr [esp], ebx
	mov dword ptr [esp+4], eax
	call power
	push eax
	pop ebx
	pop eax
	add eax, ebx
	push eax
	call outnum
	push 0
	call ExitProcess
main ENDP

END main
