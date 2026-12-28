; user_sgprs=2
; tgid_y=1
; Full-screen dim + VOV panel composite. VOV remains 512x720 CPU bitmap;
; step is supplied in table[144] as source pixels per output pixel in Q8.
target triple = "amdgcn--"
declare <4 x float> @llvm.amdgcn.image.load.2d.v4f32.i32(i32 immarg, i32, i32, <8 x i32>, i32 immarg, i32 immarg)
declare void @llvm.amdgcn.image.store.2d.v4f32.i32(<4 x float>, i32 immarg, i32, i32, <8 x i32>, i32 immarg, i32 immarg)
declare i32 @llvm.amdgcn.raw.buffer.load.i32(<4 x i32>, i32, i32, i32 immarg)

define amdgpu_cs void @main(ptr addrspace(4) inreg %tbl, i32 inreg %gx, i32 inreg %gy, i32 %tid) #0 {
entry:
  %lx = and i32 %tid, 7
  %ly = lshr i32 %tid, 3
  %bxp = shl i32 %gx, 3
  %byp = shl i32 %gy, 3
  %qx = add i32 %bxp, %lx
  %qy = add i32 %byp, %ly

  %cfgp = getelementptr i8, ptr addrspace(4) %tbl, i64 544
  %cfg = load <4 x i32>, ptr addrspace(4) %cfgp, align 16, !invariant.load !0
  %xy = extractelement <4 x i32> %cfg, i32 2
  %wh = extractelement <4 x i32> %cfg, i32 3
  %cols = and i32 %wh, 255
  %rows0 = lshr i32 %wh, 8
  %rows = and i32 %rows0, 255
  %pw = shl i32 %cols, 4
  %ph = shl i32 %rows, 4

  %extra_p = getelementptr i8, ptr addrspace(4) %tbl, i64 560
  %extra = load <4 x i32>, ptr addrspace(4) %extra_p, align 16, !invariant.load !0
  %outw = extractelement <4 x i32> %extra, i32 0
  %outh = extractelement <4 x i32> %extra, i32 1
  %screenw = extractelement <4 x i32> %extra, i32 2
  %screenh = extractelement <4 x i32> %extra, i32 3
  %stepp = getelementptr i8, ptr addrspace(4) %tbl, i64 576
  %step = load i32, ptr addrspace(4) %stepp, align 4, !invariant.load !0

  %in_screen_x = icmp ult i32 %qx, %screenw
  %in_screen_y = icmp ult i32 %qy, %screenh
  %in_screen = and i1 %in_screen_x, %in_screen_y
  br i1 %in_screen, label %screen, label %done

screen:
  %x0 = and i32 %xy, 4095
  %y00 = lshr i32 %xy, 16
  %y0 = and i32 %y00, 4095
  %panel_x = sub i32 %qx, %x0
  %panel_y = sub i32 %qy, %y0
  %inside_x = icmp ult i32 %panel_x, %outw
  %inside_y = icmp ult i32 %panel_y, %outh
  %inside = and i1 %inside_x, %inside_y

  %ptc = getelementptr i8, ptr addrspace(4) %tbl, i64 32
  %tc = load <8 x i32>, ptr addrspace(4) %ptc, align 32, !invariant.load !0
  %base = call <4 x float> @llvm.amdgcn.image.load.2d.v4f32.i32(i32 15, i32 %qx, i32 %qy, <8 x i32> %tc, i32 0, i32 0)
  %s0 = extractelement <4 x float> %base, i32 0
  %s1 = extractelement <4 x float> %base, i32 1
  %s2 = extractelement <4 x float> %base, i32 2
  %sa = extractelement <4 x float> %base, i32 3
  %dim0 = fmul float %s0, 0x3FD0000000000000
  %dim1 = fmul float %s1, 0x3FD0000000000000
  %dim2 = fmul float %s2, 0x3FD0000000000000

  br i1 %inside, label %sample, label %write_dim

sample:
  %sx0 = mul i32 %panel_x, %step
  %sx = lshr i32 %sx0, 8
  %sy0 = mul i32 %panel_y, %step
  %sy = lshr i32 %sy0, 8
  %sx_ok = icmp ult i32 %sx, %pw
  %sy_ok = icmp ult i32 %sy, %ph
  %src_ok = and i1 %sx_ok, %sy_ok
  br i1 %src_ok, label %palette_index, label %write_dim

palette_index:
  %pvp = getelementptr i8, ptr addrspace(4) %tbl, i64 512
  %vpal = load <4 x i32>, ptr addrspace(4) %pvp, align 16, !invariant.load !0
  %pvx = getelementptr i8, ptr addrspace(4) %tbl, i64 528
  %vpix = load <4 x i32>, ptr addrspace(4) %pvx, align 16, !invariant.load !0
  %rowo = mul i32 %sy, %pw
  %idx = add i32 %rowo, %sx
  %dwo = and i32 %idx, -4
  %dw = call i32 @llvm.amdgcn.raw.buffer.load.i32(<4 x i32> %vpix, i32 %dwo, i32 0, i32 0)
  %bsel = and i32 %idx, 3
  %bsh = shl i32 %bsel, 3
  %pi0 = lshr i32 %dw, %bsh
  %pi = and i32 %pi0, 255
  %transparent = icmp eq i32 %pi, 0
  br i1 %transparent, label %write_dim, label %draw

draw:
  %po = shl i32 %pi, 2
  %pc = call i32 @llvm.amdgcn.raw.buffer.load.i32(<4 x i32> %vpal, i32 %po, i32 0, i32 0)
  %c0i = and i32 %pc, 255
  %c1s = lshr i32 %pc, 8
  %c1i = and i32 %c1s, 255
  %c2s = lshr i32 %pc, 16
  %c2i = and i32 %c2s, 255
  %c3i = lshr i32 %pc, 24
  %c0 = uitofp i32 %c0i to float
  %c1 = uitofp i32 %c1i to float
  %c2 = uitofp i32 %c2i to float
  %c3 = uitofp i32 %c3i to float
  %r0 = fmul float %c0, 0x3F70101020000000
  %r1 = fmul float %c1, 0x3F70101020000000
  %r2 = fmul float %c2, 0x3F70101020000000
  %pa = fmul float %c3, 0x3F70101020000000
  %au0 = lshr i32 %wh, 16
  %au = and i32 %au0, 255
  %af = uitofp i32 %au to float
  %ga = fmul float %af, 0x3F70101020000000
  %t = fmul float %pa, %ga
  %d0 = fsub float %r0, %dim0
  %d1 = fsub float %r1, %dim1
  %d2 = fsub float %r2, %dim2
  %m0 = fmul float %d0, %t
  %m1 = fmul float %d1, %t
  %m2 = fmul float %d2, %t
  %o0 = fadd float %dim0, %m0
  %o1 = fadd float %dim1, %m1
  %o2 = fadd float %dim2, %m2
  %v0 = insertelement <4 x float> undef, float %o0, i32 0
  %v1 = insertelement <4 x float> %v0, float %o1, i32 1
  %v2 = insertelement <4 x float> %v1, float %o2, i32 2
  %over = insertelement <4 x float> %v2, float %sa, i32 3
  br label %write_color

write_dim:
  %d0v = insertelement <4 x float> undef, float %dim0, i32 0
  %d1v = insertelement <4 x float> %d0v, float %dim1, i32 1
  %d2v = insertelement <4 x float> %d1v, float %dim2, i32 2
  %dim = insertelement <4 x float> %d2v, float %sa, i32 3
  br label %write_color

write_color:
  %color = phi <4 x float> [ %over, %draw ], [ %dim, %write_dim ]
  %flags0 = lshr i32 %wh, 24
  %flags = and i32 %flags0, 255
  %write_cur0 = and i32 %flags, 2
  %write_cur = icmp ne i32 %write_cur0, 0
  br i1 %write_cur, label %w_cur, label %done

w_cur:
  call void @llvm.amdgcn.image.store.2d.v4f32.i32(<4 x float> %color, i32 15, i32 %qx, i32 %qy, <8 x i32> %tc, i32 0, i32 0)
  br label %done

done:
  ret void
}

attributes #0 = { "amdgpu-flat-work-group-size"="64,64" }
!0 = !{}
