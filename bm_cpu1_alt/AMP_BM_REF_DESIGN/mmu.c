/*
 *
 * Copyright (C) 2014 Embest Technology Co., Ltd. <http://www.embest-tech.com>
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *  - Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *  - Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *  - Neither the name of Embest Technology Co., Ltd. nor the
 *    names of its contributors may be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS", 
 * it is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 */

#include "types.h"
#include "mmap.h"
#include "amp_config.h"


u32  PageTable[4096] __attribute__ ((aligned (16*1024)));




u32  build_PGTL (void)
{
    u32  vaddr;
    u32  paddr;
    u32  i;
    u32  *pt_phys = (u32*)VIRT_TO_PHYS(PageTable);

        
    for(i = (sizeof(PageTable) / sizeof(u32)); i; i -= sizeof(u32))
	{
        pt_phys[i]=0;
    }
	
#if 1
	/* .text,.rodata,.data,.bss,svc鏍� */
    for (paddr = SDRAM_PHYS_BASE, vaddr = SDRAM_VIRT_BASE; vaddr < (SDRAM_VIRT_BASE + SDRAM_SIZE/2); vaddr += PGTL_L1_SECT_SIZE, paddr += PGTL_L1_SECT_SIZE)
        pt_phys[VADDR_TO_L1_INDEX(vaddr)] = PGTL_L1_SECT_WBWA_ENTRY(paddr , 0, 0, 0, AP_PRW_URW, 1, 0); //wbwa
   
	/* ddr鍏变韩鍐呭瓨 */
	for (paddr = 0x20000000, vaddr = 0x20000000; vaddr < 0x21000000; vaddr += PGTL_L1_SECT_SIZE, paddr += PGTL_L1_SECT_SIZE) 
		pt_phys[VADDR_TO_L1_INDEX(vaddr)] = PGTL_L1_SECT_WBWA_ENTRY(paddr , 0, 0, 0, AP_PRW_URW, 1, 0); //wbwa

	/* 澶栬鍖哄煙 */
    for (paddr = 0xfff00000, vaddr = 0xfff00000; vaddr >= 0xfc000000; vaddr -= PGTL_L1_SECT_SIZE, paddr -= PGTL_L1_SECT_SIZE)
        pt_phys[VADDR_TO_L1_INDEX(vaddr)] = PGTL_L1_SECT_ENTRY(paddr, MEM_SHARE_DEVICE , 0, 0, 0, AP_PRW_URW, 1, 0); //sd

	/* sram鍏变韩鍐呭瓨 */
	paddr = 0xfff00000;
	vaddr = 0x21000000; 
	pt_phys[VADDR_TO_L1_INDEX(vaddr)] = PGTL_L1_SECT_WBWA_ENTRY(paddr , 0, 0, 0, AP_PRW_URW, 1, 0); //wbwa
	
	/* 鍒嗛厤缁欏爢浣跨敤锛屽皢0x0鍒�0x10000000鐨�256m铏氭嫙鍦板潃鏄犲皠鍒�0x30000000鍒�0x40000000鐨�256m鐗╃悊鍦板潃 */
	for (paddr = 0x30000000, vaddr = 0x0; vaddr < 0x10000000; vaddr += PGTL_L1_SECT_SIZE, paddr += PGTL_L1_SECT_SIZE) 
		pt_phys[VADDR_TO_L1_INDEX(vaddr)] = PGTL_L1_SECT_WBWA_ENTRY(paddr , 0, 0, 0, AP_PRW_URW, 1, 0); //wbwa
#endif

#if 0
	/* 鍒嗛厤缁欏爢鍜屾爤浣跨敤*/
	//灏嗗皢0x0鍒�0x1cffffff鐨�464m铏氭嫙鍦板潃鏄犲皠鍒�0x20000000鍒�0x3cffffff鐨�464m鐗╃悊鍦板潃 */
	for (paddr = 0x20000000, vaddr = 0x0; vaddr < 0x1d000000; vaddr += PGTL_L1_SECT_SIZE, paddr += PGTL_L1_SECT_SIZE)
		pt_phys[VADDR_TO_L1_INDEX(vaddr)] = PGTL_L1_SECT_WBWA_ENTRY(paddr , 0, 0, 0, AP_PRW_URW, 1, 0); //wbwa
	   
	/* 鍒嗛厤缁�.text .rodata .data .bss娈典娇鐢紝鐗瑰埆瑕佹敞鎰忕殑鏄櫎浜嗙敤鎴锋爤涔嬪鐨勫叾浠栧紓甯告爤閮藉湪.data娈典腑 */
	//灏�0x3d000000鍒�0x3dffffff鐨�16m铏氭嫙鍦板潃鏄犲皠鍒�0x3d000000鍒�0x3dffffff鐨�16m鐗╃悊鍦板潃 */
	for (paddr = 0x3d000000, vaddr = 0x3d000000; vaddr < 0x3e000000; vaddr += PGTL_L1_SECT_SIZE, paddr += PGTL_L1_SECT_SIZE)
		pt_phys[VADDR_TO_L1_INDEX(vaddr)] = PGTL_L1_SECT_WBWA_ENTRY(paddr , 0, 0, 0, AP_PRW_URW, 1, 0); //wbwa

	/* 16m锛屽垎閰嶇粰ddr鍏变韩鍐呭瓨鍖哄煙浣跨敤,鍙互璁剧疆鎴愮紦瀛樺拰涓嶇紦瀛橈紝涔熷彲浠ヨ缃鍧楀叡浜唴瀛橈紝杩欓噷鍏堟槧灏勪负涓�鍧楃紦瀛樼殑 */
	// 灏�0x1e000000鍒�0x1effffff鐨�16m铏氭嫙鍦板潃鏄犲皠鍒�0x3f000000鍒�0x3fffffff鐨�16m鐗╃悊鍦板潃
	for (paddr = 0x3f000000, vaddr = 0x1e000000; vaddr < 0x1f000000; vaddr += PGTL_L1_SECT_SIZE, paddr += PGTL_L1_SECT_SIZE)
		pt_phys[VADDR_TO_L1_INDEX(vaddr)] = PGTL_L1_SECT_WBWA_ENTRY(paddr , 0, 0, 0, AP_PRW_URW, 1, 0); //wbwa	

	/* 鐗囦笂ram鏄犲皠锛岃櫧鐒舵槧灏勪簡1m锛屼絾璁块棶鏃跺彧鑳借闂《閮�64kb ocram瀵瑰簲鐨勭┖闂达紝鍚﹀垯閫氳繃wbwa鐨勬柟寮忚闂璁惧尯鍩熶笉鐭ラ亾浼氫骇鐢熶粈涔堝悗鏋� */
	// 灏�0x1ff00000鍒�0x1fffffff鐨�1m铏氭嫙鍦板潃鏄犲皠鍒�0xfff00000鍒�0xffffffff鐨�1m鐗╃悊鍦板潃 
	paddr = 0xfff00000;
	vaddr = 0x1ff00000; 
	pt_phys[VADDR_TO_L1_INDEX(vaddr)] = PGTL_L1_SECT_WBWA_ENTRY(paddr , 0, 0, 0, AP_PRW_URW, 1, 0); //wbwa	

	/* 澶栬鍖哄煙鏄犲皠 */
	// 灏�0xfc000000鍒�0xffffffff鐨�64m铏氭嫙鍦板潃鏄犲皠鍒�0xfc000000鍒�0xffffffff鐨�64m鐗╃悊鍦板潃
    for (paddr = 0xfff00000, vaddr = 0xfff00000; vaddr >= 0xfc000000; vaddr -= PGTL_L1_SECT_SIZE, paddr -= PGTL_L1_SECT_SIZE)
        pt_phys[VADDR_TO_L1_INDEX(vaddr)] = PGTL_L1_SECT_ENTRY(paddr, MEM_SHARE_DEVICE , 1, 0, 0, AP_PRW_URW, 1, 0); //sd	

#endif
    return (u32)pt_phys;
}


