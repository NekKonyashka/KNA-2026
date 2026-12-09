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

.data
	v4_x BYTE 256 dup(0)

.code

fn__xF4_xF3_xED_xEAfn PROC
	push ebp
	mov ebp, esp
	mov esp, ebp
	pop ebp
	ret 0
fn__xF4_xF3_xED_xEAfn ENDP

main PROC
	push ebp
	mov ebp, esp
	mov byte ptr v4_x, 0
	lea eax, v4_x
	push eax
	call inptxt
	lea eax, v4_x
	push eax
	call outtxt
	push 0
	call ExitProcess
main ENDP

END main
