; The guarded native purchase CALL passes only the item in RCX. Its caller
; retains the vendor in RBX and the authoritative game in R13. This leaf
; adapter adds those arguments without changing the stack or nonvolatile regs.
EXTERN TownVendorPurchaseAllowed:PROC
.code
TownVendorPurchaseBridge PROC
    mov rdx, rbx
    mov r8, r13
    jmp TownVendorPurchaseAllowed
TownVendorPurchaseBridge ENDP
END
