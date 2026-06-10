/*
 * (C) Copyright 2010
 * Texas Instruments, <www.ti.com>
 *
 * Aneesh V <aneesh@ti.com>
 *
 * See file CREDITS for list of people who contributed to this
 * project.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of
 * the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston,
 * MA 02111-1307 USA
 */
#include <common.h>
#include <spl.h>
#include <asm/u-boot.h>
#include <nand.h>
#include <fat.h>
#include <version.h>
#include <i2c.h>
#include <image.h>
#include <malloc.h>
#include <linux/compiler.h>
#include <asm/io.h>
#include <watchdog.h>
#include <asm/arch/sdram.h>


DECLARE_GLOBAL_DATA_PTR;

#ifndef CONFIG_SYS_UBOOT_START
#define CONFIG_SYS_UBOOT_START	CONFIG_SYS_TEXT_BASE
#endif
#ifndef CONFIG_SYS_MONITOR_LEN
#define CONFIG_SYS_MONITOR_LEN	(200 * 1024)
#endif

u32 *boot_params_ptr = NULL;
struct spl_image_info spl_image;

/* Define board data structure */
static bd_t bdata __attribute__ ((section(".data")));

inline void hang(void)
{
	puts("### ERROR ### Please RESET the board ###\n");
	for (;;)
		;
}

/*
 * Default function to determine if u-boot or the OS should
 * be started. This implementation always returns 1.
 *
 * Please implement your own board specific funcion to do this.
 *
 * RETURN
 * 0 to not start u-boot
 * positive if u-boot should start
 */
#ifdef CONFIG_SPL_OS_BOOT
__weak int spl_start_uboot(void)
{
	puts("SPL: Please implement spl_start_uboot() for your board\n");
	puts("SPL: Direct Linux boot not active!\n");
	return 1;
}
#endif

/*
 * Weak default function for board specific cleanup/preparation before
 * Linux boot. Some boards/platforms might not need it, so just provide
 * an empty stub here.
 */
__weak void spl_board_prepare_for_linux(void)
{
	/* Nothing to do! */
}

void spl_parse_image_header(const struct image_header *header)
{
	u32 header_size = sizeof(struct image_header);

	if (image_get_magic(header) == IH_MAGIC) {
		if (spl_image.flags & SPL_COPY_PAYLOAD_ONLY) {
			/*
			 * On some system (e.g. powerpc), the load-address and
			 * entry-point is located at address 0. We can't load
			 * to 0-0x40. So skip header in this case.
			 */
			spl_image.load_addr = image_get_load(header);
			spl_image.entry_point = image_get_ep(header);
			spl_image.size = image_get_data_size(header);
		} else {
			spl_image.entry_point = image_get_load(header);
			/* Load including the header */
			spl_image.load_addr = spl_image.entry_point -
				header_size;
			spl_image.size = image_get_data_size(header) +
				header_size;
		}
		spl_image.os = image_get_os(header);
		spl_image.name = image_get_name(header);
		spl_image.crc = image_get_dcrc(header);
		spl_image.crc_size = image_get_data_size(header);
		debug("spl: payload image: %s load addr: 0x%x size: %d\n",
			spl_image.name, spl_image.load_addr, spl_image.size);
	} else {
		/* Signature not found - assume u-boot.bin */
		debug("mkimage signature not found - ih_magic = %x\n",
			header->ih_magic);
		/* Let's assume U-Boot will not be more than 200 KB */
		spl_image.size = CONFIG_SYS_MONITOR_LEN;
		spl_image.entry_point = CONFIG_SYS_UBOOT_START;
		spl_image.load_addr = CONFIG_SYS_TEXT_BASE;
		spl_image.os = IH_OS_U_BOOT;
		spl_image.name = "U-Boot";
		spl_image.crc_size = 0;
	}
}

__weak void __noreturn jump_to_image_no_args(struct spl_image_info *spl_image)
{
	typedef void __noreturn (*image_entry_noargs_t)(u32 *);
	image_entry_noargs_t image_entry =
			(image_entry_noargs_t) spl_image->entry_point;

#ifdef CONFIG_HW_WATCHDOG
	WATCHDOG_RESET();
#endif
#ifdef CONFIG_SPL_CHECKSUM_NEXT_IMAGE
	u32 calculated_crc;
	if (spl_image->crc_size != 0) {
#if defined(CONFIG_SPL_SDRAM_ECC_PADDING) && !defined(CONFIG_SPL_SPI_XIP)
		/*
		 * do additional memory initialization / padding to avoid
		 * the false double bit error (DBE) during read back
		 * (for checksum purpose) when ECC is enabled
		 */
		debug("Padding the SDRAM to avoid false ECC DBE\n");
		memset((unsigned char *)
			(spl_image->entry_point + spl_image->crc_size),
			0, CONFIG_SPL_SDRAM_ECC_PADDING);
#endif
		debug("Verifying Checksum ... ");
		calculated_crc = crc32_wd(0,
			(unsigned char *)spl_image->entry_point,
			spl_image->crc_size, CHUNKSZ_CRC32);
		if (calculated_crc != spl_image->crc) {
			puts("Bad image with mismatched CRC\n");
			debug("CRC calculate from 0x%08x "
				"with length 0x%08x\n",
				spl_image->entry_point, spl_image->size);
			debug("CRC Result : Expected 0x%08x "
				"Calculated 0x%08x\n",
				spl_image->crc, calculated_crc);
			hang();
		} else
			debug("OK\n");
	}
#endif

#if (CONFIG_PRELOADER_SDRAM_SCRUB_REMAIN_REGION == 1)
	/* Ensure scrubbing finished before hand over to next stage */
	sdram_scrub_remain_region_finish();
#endif /* CONFIG_PRELOADER_SDRAM_SCRUB_REMAIN_REGION */

	debug("image entry point: 0x%X\n", spl_image->entry_point);
	/* Pass the saved boot_params from rom code */
#if defined(CONFIG_VIRTIO) || defined(CONFIG_ZEBU)
	image_entry = (image_entry_noargs_t)0x80100000;
#endif
#if defined(CONFIG_SOCFPGA) && (CONFIG_PRELOADER_STATE_REG_ENABLE == 1)
	/* to indicate a successful run */
	writel(CONFIG_PRELOADER_STATE_VALID, CONFIG_PRELOADER_STATE_REG);
#endif
#ifdef CONFIG_HW_WATCHDOG
	WATCHDOG_RESET();
#endif

	image_entry((u32 *)boot_params_ptr);
}

#ifdef CONFIG_SPL_RAM_DEVICE
static void spl_ram_load_image(void)
{
	const struct image_header *header;

	/*
	 * Get the header.  It will point to an address defined by handoff
	 * which will tell where the image located inside the flash. For
	 * now, it will temporary fixed to address pointed by U-Boot.
	 */
	header = (struct image_header *)
		(CONFIG_SYS_TEXT_BASE -	sizeof(struct image_header));

	spl_parse_image_header(header);
}
#endif


/****************************************************************************************
 @ yeshen private code part 1 begin
 ****************************************************************************************/
#define SPL_YESHEN_TEST

//#define LOAD_MAIN
//#define LOAD_FPGA
//#define YESHEN_TMP_TEST

#ifdef SPL_YESHEN_TEST

#include <spi_flash.h>
#include <configs/socfpga_common.h>
#include <asm/arch-socfpga/fpga_manager.h>
#include <linux/string.h>




/* Receive Buffer Register,Transmit Holding Register,Divisor Latch Low */
#define RBR_THR_DLL 0xFFC02000  

/* This register enables/disables receive and transmit interrupts and also
controls the most-significant 8-bits of the baud rate divisor */
#define IER_DLH 0xFFC02004

/* Returns interrupt identification and FIFO enable/disable when read */
#define IIR 0xFFC02008

/* Controls FIFO Operations when written. */
#define FCR 0xFFC02008

/* Formats serial data */
#define LCR 0xFFC0200C

/* Reports status of transmit and receive. */
#define LSR 0xFFC02014

/* indicates the number of data entries in the transmit FIFO. */
#define TFL 0xFFC02080

/* Indicates the number of data entries in the receive FIFO. */
#define RFL 0xFFC02084

/* ddr临时存放串口接收的数据的缓存地址 */
#define YESHEN_MEM_ADDR 0x30000000
#define YESHEN_MEM_SIZE 0x800000	

/* fpga镜像烧写到qspi中的地址 */
#define YESHEN_QSPI_FPGA_OFFS  0x640000	
/* fpga镜像最大长度 */
#define YESHEN_QSPI_FPGA_SIZE  0x700000	

/* fpga配置时从qspi读出fpga镜像后存放的临时地址，用YESHEN_MEM_ADDR */
#define YESHEN_FPGA_RBF_BASE   0x30000000

/* main.img烧写到qspi中的地址 */
#define YESHEN_QSPI_IMAGE_OFFS 		0x60000
#define YESHEN_QSPI_IMAGE_OFFS_COPY 0x200000

/* bm.bin烧写到qspi中的地址 */
#define YESHEN_QSPI_BM_OFFS 		0x300000
/* bm.bin运行ddr地址 */
#define YESHEN_DDR_BM_OFFS 			0x1E000000


#define rYESHEN_MEM_ADDR(offset) (*(volatile unsigned char*)(YESHEN_MEM_ADDR+offset))


#define HPS_GPIO0_BASE_ADDR		0xff708000
#define HPS_GPIO_DIR_OFFSET		0x4
#define HPS_GPIO_DAT_OFFSET		0x0



/* OSC1TIMER0的寄存器基地址 */
#define YESHEN_TIMER_ADDRESS 0xFFD00000

/* 用户自定义计数模式时加载的计数值 */
#define YESHEN_TIMER_LOAD_VAL 0x77777777

/* 定时器的时钟频率 */
#define YESHEN_TIMER_CLOCK_KHZ 25000

/* 定时器寄存器组结构体 */
struct yeshen_timer {
	u32	load_val;		//加载计数值
	u32	curr_val;		//读取当前计数值
	u32	ctrl;			//控制寄存器，使能禁止计时器，选择用户模式或自由模式，中断屏蔽
	u32	eoi;			//清除中断
	u32	int_stat;		//中断状态
};

/* OSC1TIMER0 */
static const struct yeshen_timer *yeshen_timer_base = (void *)YESHEN_TIMER_ADDRESS;

/* 置1代表烧写阶段串口有数据，执行yeshen烧写启动步骤，否则跳过使用默认方式启动 */
static u32 yeshen_flag = 0;


static struct spi_flash *yeshen_flash;

/* 检测串口是否接收到数据 */
static u32 yeshen_tstc(void)
{
	
	return (readl(LSR) & 0x1) != 0;

}

static void yeshen_puts(const char *str)
{
	while (*str)
		putc(*str++);
}



static void hang_yeshen(void)
{
	while(1) ;
}

static void delay_yeshen(void)
{
	volatile u32 i = 0x3FFFFF;
	while(i>0) i--;

}

static unsigned long yeshen_aligned_size(unsigned long img_size, unsigned long sector_size)
{
	unsigned long aligned_size;
	aligned_size = (img_size + sector_size - 1) / sector_size;
	aligned_size = aligned_size * sector_size;
	
	return aligned_size;
}

static void yeshen_reset_uart0(void)
{
	u32 reg;
	reg = readl(0xFFD05014);
	reg |= 0x1<<16;
	writel(reg, 0xFFD05014);
	
	delay_yeshen();
	
	reg = readl(0xFFD05014);
	reg &= ~(0x1<<16);
	writel(reg, 0xFFD05014);

}



/* 初始化计时器OSC1TIMER0 */
static void yeshen_timer_init(void)
{
    u32 reg;
    
    /* 禁止计时器 */
    reg = readl(&yeshen_timer_base->ctrl);
    reg &= ~(0x1<<0);
    writel(reg, &yeshen_timer_base->ctrl);
    
    /* 选择用户自定义计数模式 */
    reg = readl(&yeshen_timer_base->ctrl);
    reg |= 0x1<<1;
    writel(reg, &yeshen_timer_base->ctrl);
        
    /* 屏蔽计时器中断 */
     reg = readl(&yeshen_timer_base->ctrl);
     reg |= 0x1<<2;
    writel(reg, &yeshen_timer_base->ctrl);
    
    /* 加载计数值 */
	writel(YESHEN_TIMER_LOAD_VAL, &yeshen_timer_base->load_val);	
    
    /* 使能计时器 */
    reg = readl(&yeshen_timer_base->ctrl);
    reg |= 0x1<<0;
    writel(reg, &yeshen_timer_base->ctrl);    


}


/* 读取计时器的当前计数值 */
static u32 yeshen_read_timer(void)
{
	return readl(&yeshen_timer_base->curr_val);
}


/* 延时msec毫秒 */
static void yeshen_mdelay(unsigned int msec)
{
	unsigned int now, last;
	int tmo;
	
	tmo = msec * YESHEN_TIMER_CLOCK_KHZ;	//msec毫秒对应的定时器时钟周期计数
	last = yeshen_read_timer();				//读取当前周期计数值
    
    /* tmo减少到小于或等于0说明延时到了 */
	while (tmo > 0) {
		if (yeshen_tstc()) {
			yeshen_flag = 1;
			break;
		}
		now = yeshen_read_timer();	//读取当前周期计数值
		if (last >= now)	// 一般情况，计数寄存器没有益出
			tmo -= last - now;
		else				// 计数寄存器益出 
			tmo -= YESHEN_TIMER_LOAD_VAL - now + last;
		last = now;
	}
}

/* 延时msec毫秒 */
static void yeshen_mdelay_nobreak(unsigned int msec)
{
	unsigned int now, last;
	int tmo;
	
	tmo = msec * YESHEN_TIMER_CLOCK_KHZ;	//msec毫秒对应的定时器时钟周期计数
	last = yeshen_read_timer();				//读取当前周期计数值
    
    /* tmo减少到小于或等于0说明延时到了 */
	while (tmo > 0) {
		now = yeshen_read_timer();	//读取当前周期计数值
		if (last >= now)	// 一般情况，计数寄存器没有益出
			tmo -= last - now;
		else				// 计数寄存器益出 
			tmo -= YESHEN_TIMER_LOAD_VAL - now + last;
		last = now;
	}
}



static void yeshen_gpio_init(void)
{
	u32 reg;
	reg =  readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET);		
	reg |= 0x1<<15;
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET);			//gpio15配置为输出

	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg |= 0x1<<15;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);			//gpio15输出高电平,灭

	reg =  readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET);		
	reg |= 0x1<<17;
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET);			//gpio17配置为输出

	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg |= 0x1<<17;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);			//gpio17输出高电平,灭

}

static void yeshen_gpio_close(void)
{
	u32 reg;
	reg =  readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET);		
	reg &= ~(0x1<<15);
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET);			//gpio15配置为输入

	reg =  readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET);		
	reg &= ~(0x1<<17);
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET);			//gpio17配置为输入


}


static void led15_off(void)
{
	u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg |= 0x1<<15;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);			//gpio15输出高电平,灭
}

static void led15_on(void)
{
	u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg &= ~(0x1<<15);	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);			//gpio15输出低电平，亮

}


static void led15_blink(void)
{
	u32 reg;
	reg = readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
	reg ^= (0x1<<15);
	writel(reg, (volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio15切换高低电平，以便闪烁

}

static void led17_off(void)
{
	u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg |= 0x1<<17;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);			//gpio17输出高电平，灭

}

static void led17_on(void)
{
	u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg &= ~(0x1<<17);	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);			//gpio17输出低电平，亮

}


static void led17_blink(void)
{
	u32 reg;
	reg = readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
	reg ^= (0x1<<17);
	writel(reg, (volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio17切换高低电平，以便闪烁

}

static void yeshen_mem_init(void)
{
	memset(YESHEN_MEM_ADDR, 0, YESHEN_MEM_SIZE);	//将接收串口数据的内存清零
}

/* 将串口的数据连续读到YESHEN_MEM_ADDR起始的内存中 */
static void readintobuf_yeshen(int cnt)
{

	int i;
	u8 ch;
	static u8 *p = YESHEN_MEM_ADDR;
	for(i=0; i<cnt; i++,p++){
		ch = readb(RBR_THR_DLL);
		writeb(ch, p);
	}
}


static void gpio_led_test(void)
{
    gpio_init();	//初始化gpio15为输出，默认输出高电平，因此开始led亮
    for (;;) {
        delay_yeshen();		//延时
        led15_blink();		//切换gpio电平，led由灭变亮或者由亮变灭
    }
}


static void timer_test(void)
{
	yeshen_timer_init();
	for (;;) {
		yeshen_mdelay(1000);
		putc('a');		//每隔一秒打印一个a
	}
}

/* 初始化qspi */
static void yeshen_qspi_init(void)
{
	/* 初始化flash */
	yeshen_flash = spi_flash_probe(CONFIG_SPL_SPI_BUS, CONFIG_SPL_SPI_CS,
				CONFIG_SF_DEFAULT_SPEED, CONFIG_SF_DEFAULT_MODE);
	if(!yeshen_flash) {
		yeshen_puts("yeshen_qspi_init failed.\n");
		hang_yeshen();
	}

}


static void qspi_test(void)
{
	#define SPI_WRITE_BUF_SIZE 0x800
	#define SPI_READ_BUF_SIZE 0x800
	
	u8 write_buf[SPI_WRITE_BUF_SIZE] = {0};
	u8 read_buf[SPI_READ_BUF_SIZE] = {0};
	
	u32 erase_offset = 0x0;
	size_t erase_len = 0x10000; //64kb
	u32 write_offset = 0x0;
	size_t write_len = 0x400; //1kb
	u32 read_offset = 0x0;
	size_t read_len = 0x400; //1kb

	s32 ret;

	memset(write_buf, 'a', write_len);
	
	/* 初始化flash */
/*	struct spi_flash *flash;
	flash = spi_flash_probe(CONFIG_SPL_SPI_BUS, CONFIG_SPL_SPI_CS,
				CONFIG_SF_DEFAULT_SPEED, CONFIG_SF_DEFAULT_MODE);
	if(!flash) {
		yeshen_puts("SPI probe failed.\n");
		hang_yeshen();
	}
*/
	/* 擦除flash前64kb */
	ret = spi_flash_erase(yeshen_flash, erase_offset, erase_len);
	if (ret < 0)
		yeshen_puts("SPI erase failed.\n");
	/* 将write_buf前1kb写入flash前1kb中 */
	ret = spi_flash_write(yeshen_flash, write_offset, write_len, write_buf);
	if (ret < 0)
		yeshen_puts("SPI write failed.\n");	
	/* 从flash前1kb中读出数据到read_buf中 */
	ret = spi_flash_read(yeshen_flash, read_offset, read_len, read_buf);
	if (ret < 0)
		yeshen_puts("SPI read failed.\n");

	read_buf[10] = 0;
	yeshen_puts(read_buf);		//打印前10字节

}


static void yeshen_qspi_load_image_test(void)
{
	
	struct image_header *header;
	s32 ret;

	/*
	 * Load main.img from SPI flash into DDR,and them write back to spi,and read to ddr,and boot
	 */
/*	struct spi_flash *flash;
	flash = spi_flash_probe(CONFIG_SPL_SPI_BUS, CONFIG_SPL_SPI_CS,
							CONFIG_SF_DEFAULT_SPEED, CONFIG_SF_DEFAULT_MODE);
	if (!flash) {
		puts("SPI probe failed.\n");
		hang_yeshen();
	}
*/

	/* 使用YESHEN_MEM_ADDR作为main.img头部的临时加载地址 */
	header = (struct image_header *)(YESHEN_MEM_ADDR);

	/* 从qspi中读取main.img的64字节头部 */
	ret = spi_flash_read(yeshen_flash, YESHEN_QSPI_IMAGE_OFFS, 0x40,
						(void *) header);
	if(ret < 0)
		yeshen_puts("read 64bytes head wrong\n");
	
	/* 分析头部信息，提取main.img镜像长度和最终加载地址等信息到spl_image中 */
	spl_parse_image_header(header);
	printf("main.img size: %d\nmain.img load_addr: %p\n", 
			spl_image.size, spl_image.load_addr);

	/* step1将main.img从qspi读到YESHEN_MEM_ADDR */
	ret = spi_flash_read(yeshen_flash, YESHEN_QSPI_IMAGE_OFFS,
			  			 spl_image.size, YESHEN_MEM_ADDR);
	if(ret < 0)
		yeshen_puts("step1 wrong\n");

	/* step2将main.img从ddr的YESHEN_MEM_ADDR地址写到qspi的YESHEN_QSPI_IMAGE_OFFS_COPY地址中 */
	ret = spi_flash_erase(yeshen_flash, YESHEN_QSPI_IMAGE_OFFS_COPY, 
							yeshen_aligned_size(spl_image.size, 0x10000));
	if (ret < 0)
		yeshen_puts("step2 SPI erase failed.\n");
	ret = spi_flash_write(yeshen_flash, YESHEN_QSPI_IMAGE_OFFS_COPY,
					spl_image.size, YESHEN_MEM_ADDR);
	if(ret < 0)
		yeshen_puts("step2 wrong\n");

	/* step3将main.img从qspi的YESHEN_QSPI_IMAGE_OFFS_COPY地址读到ddr最终加载运行地址中 */
	ret = spi_flash_read(yeshen_flash, YESHEN_QSPI_IMAGE_OFFS_COPY,
			  	   spl_image.size, (void *)spl_image.load_addr);
	if(ret < 0)
		yeshen_puts("step3 wrong\n");
		
	/* test将main.img从qspi读到ddr最终加载运行地址中 */
/*	ret = spi_flash_read(yeshen_flash, YESHEN_QSPI_IMAGE_OFFS,
			  	   spl_image.size, (void *)spl_image.load_addr);
	if(ret < 0)
		yeshen_puts("step4 wrong\n");
*/	
}


/* 通过串口将main.img读到内存，读完后一次性写到qspi中 */
static void yeshen_uart_to_qspi_load_main(void)
{
	s32 val, ret, cnt = 0, max = 0, num = 0;

/*	struct spi_flash *flash;
	flash = spi_flash_probe(CONFIG_SPL_SPI_BUS, CONFIG_SPL_SPI_CS,
							CONFIG_SF_DEFAULT_SPEED, CONFIG_SF_DEFAULT_MODE);
	if (!flash) {
		puts("SPI probe failed.\n");
		hang_yeshen();
	}
*/
	writel(0x0, IER_DLH);			//屏蔽所有串口中断
	writel(0x1, FCR); 		//使能fifo
	if((readl(IIR) & 0xC0) == 0xC0) 	//表示fifo确实已使能
		yeshen_puts("\nfifo enable\n");

	//memset(YESHEN_MEM_ADDR, 0, YESHEN_MEM_SIZE);	//将接收串口数据的内存清零
	yeshen_puts("begin reading uart\n");
	for (;;) {
		val = readl(RFL);				//读取fifo中当前有多少字节数据
		if(val > max){					//实时维护fifo最大值
			max = val;
			printf("max data of fifo now:%d\n",max);
		}

		if(val > 0){
			readintobuf_yeshen(val);	//读取当前fifo中的所有数据到指定内存
			num += val;
			cnt = 0;
		}else{
			cnt += 1;			
		}

		if(cnt > 0xFFFFFF){			//接收结束,一次性写到qspi中
			printf("the total number recevied from uart are %d bytes\n",num);
			ret = spi_flash_erase(yeshen_flash, YESHEN_QSPI_IMAGE_OFFS, 
									yeshen_aligned_size(num, 0x10000));
			if (ret < 0)
				yeshen_puts("qspi erase wrong\n");
			ret = spi_flash_write(yeshen_flash, YESHEN_QSPI_IMAGE_OFFS,
									num, YESHEN_MEM_ADDR);
			if(ret < 0)
				yeshen_puts("qspi write wrong\n");
			break;
		}
	}	

}

/* 通过串口将fpga镜像读到内存，读完后一次性写到qspi中 */
static void yeshen_uart_to_qspi_load_fpga(void)
{
	s32 val, ret, cnt = 0, max = 0, num = 0;
	
/*	struct spi_flash *flash;
	flash = spi_flash_probe(CONFIG_SPL_SPI_BUS, CONFIG_SPL_SPI_CS,
							CONFIG_SF_DEFAULT_SPEED, CONFIG_SF_DEFAULT_MODE);
	if (!flash) {
		puts("SPI probe failed.\n");
		hang_yeshen();
	}
*/
	writel(0x0, IER_DLH);			//屏蔽所有串口中断
	writel(0x1, FCR); 		//使能fifo
	if((readl(IIR) & 0xC0) == 0xC0) 	//表示fifo确实已使能
		yeshen_puts("\nfifo enable\n");

	//memset(YESHEN_MEM_ADDR, 0, YESHEN_MEM_SIZE);	//将接收串口数据的内存清零
	yeshen_puts("begin reading uart\n");
	for (;;) {
		val = readl(RFL);				//读取fifo中当前有多少字节数据
		if(val > max){					//实时维护fifo最大值
			max = val;
			printf("max data of fifo now:%d\n",max);
		}

		if(val > 0){
			readintobuf_yeshen(val);	//读取当前fifo中的所有数据到指定内存
			num += val;
			cnt = 0;
		}else{
			cnt += 1;			
		}

		if(cnt > 0xFFFFFF){			//接收结束
			printf("the total number recevied from uart are %d bytes\n",num);
			ret = spi_flash_erase(yeshen_flash, YESHEN_QSPI_FPGA_OFFS, 
								yeshen_aligned_size(num, 0x10000));
			if (ret < 0)
				yeshen_puts("qspi erase wrong\n");
			ret = spi_flash_write(yeshen_flash, YESHEN_QSPI_FPGA_OFFS,
									num, YESHEN_MEM_ADDR);
			if(ret < 0)
				yeshen_puts("qspi write wrong\n");
			break;
		}
	}	

}


/* 将fpga镜像从qspi读到ddr中，为了后续配置 */
static s32 yeshen_qspi_load_rbf(void)
{
/*	struct spi_flash *flash;
	flash = spi_flash_probe(CONFIG_SPL_SPI_BUS, CONFIG_SPL_SPI_CS,
							CONFIG_SF_DEFAULT_SPEED, CONFIG_SF_DEFAULT_MODE);
	if (!flash) {
		puts("SPI probe failed.\n");
		hang_yeshen();
	}
*/
	
	spi_flash_read(yeshen_flash, YESHEN_QSPI_FPGA_OFFS,
				YESHEN_QSPI_FPGA_SIZE, (void *)YESHEN_FPGA_RBF_BASE);

	return 0;

}


extern char secondary_trampoline, secondary_trampoline_end;

static void yeshen_boot_on_cpu1(void)
{

	int trampoline_size;

	/* 映射复位异常向量 */
	trampoline_size = &secondary_trampoline_end - &secondary_trampoline;
	memcpy(0, &secondary_trampoline, trampoline_size);
	
	/* 将cpu1_addr作为CPU1启动运行的地址 */
	writel(YESHEN_DDR_BM_OFFS, 0xffd080c4);

	asm __volatile__("dsb");

	/* 将CPU1从复位状态释放 */
	writel(0x0, 0xffd05010);	

	asm __volatile__("dsb");

}



#endif
/****************************************************************************************
 @ yeshen private code part 1 end
 ****************************************************************************************/



void board_init_r(gd_t *dummy1, ulong dummy2)
{
	u32 boot_device;
	debug(">>spl:board_init_r()\n");

#ifdef CONFIG_SYS_SPL_MALLOC_START
	mem_malloc_init(CONFIG_SYS_SPL_MALLOC_START,
			CONFIG_SYS_SPL_MALLOC_SIZE);
#endif

#ifndef CONFIG_PPC
	/*
	 * timer_init() does not exist on PPC systems. The timer is initialized
	 * and enabled (decrementer) in interrupt_init() here.
	 */
	timer_init();
#endif

#ifdef CONFIG_SPL_BOARD_INIT
	spl_board_init();		/* 核心初始化 */
#endif

/****************************************************************************************
 @ yeshen private code part 2 begin
****************************************************************************************/
#ifdef SPL_YESHEN_TEST

#if 1
	yeshen_mdelay(2000);
	yeshen_puts("It's yeshen show time\n");
	
	yeshen_gpio_init(); //初始化GPIO
	yeshen_qspi_init(); //初始化qspi
	yeshen_mem_init();	//初始化存放从串口接收数据后存放的内存，清0
	
	led17_on(); 		//led 17 点亮
	yeshen_mdelay(5000);
	led17_off();		//在5秒延时如果没有数据打断，则跳过，不烧写镜像，执行默认加载启动
						//否则执行烧写main.img或fpga镜像，然后启动
#endif

#ifdef YESHEN_TMP_TEST		
	yeshen_qspi_load_image_test();		
	s32 i = 0, test_y;
	/* 烧写完毕后会闪几下led 17 */
	while (i < 8) {
		yeshen_mdelay_nobreak(500);
		led17_blink();
		i++;
	}
	yeshen_gpio_close();

	/* now i configue rbf,make it run */
	if (!yeshen_qspi_load_rbf())
		yeshen_puts("load fpga rbf is ok!\n");
	
	if ((test_y = fpgamgr_program_fpga((const unsigned long *)YESHEN_FPGA_RBF_BASE,
												YESHEN_QSPI_FPGA_SIZE)) < 0)		// 从ddr中配置fpga
		printf("config fpga failed!return %d\r\n",test_y);
	else 
		yeshen_puts("config fpga OK!\r\n");
			
	yeshen_mdelay(2000);
	//spl_board_init();
	yeshen_mdelay(10000);
	yeshen_puts("It's yeshen show time....\n"); 		
		
	hang_yeshen();
#endif
	/* for test */			
			
#ifdef LOAD_MAIN		
	if (yeshen_flag) {
		yeshen_puts("begin to load main form uart\n");
		yeshen_uart_to_qspi_load_main();		//通过串口接收main.img烧写到qspi中
		
		/* 烧写完毕后会闪5下led 17 */
		s32 i = 0;
		while (i < 8) {
			yeshen_mdelay_nobreak(500);
			led17_blink();
			i++;
		}
		yeshen_gpio_close();
	} 
#endif
		
#ifdef LOAD_FPGA
	if (yeshen_flag) {
		yeshen_puts("begin to load rbf form uart\n");
		yeshen_uart_to_qspi_load_fpga();		//通过串口接收fpga镜像烧写到qspi中
		
		/* 烧写完毕后会闪5下led 17 */
		s32 i = 0, test_y;
		while (i < 8) {
			yeshen_mdelay_nobreak(500);
			led17_blink();
			i++;
		}
		yeshen_gpio_close();

		/* now i configue rbf,make it run */
		if (!yeshen_qspi_load_rbf())		// 从qspi中加载fpga固件到ddr 
			yeshen_puts("load fpga rbf is ok!\n");
		
		if ((test_y = fpgamgr_program_fpga((const unsigned long *)YESHEN_FPGA_RBF_BASE,
											YESHEN_QSPI_FPGA_SIZE)) < 0) {		// 从ddr中配置fpga 
			printf("config fpga failed!return %d\r\n",test_y);	
		} else { 
			yeshen_reset_uart0();
			yeshen_puts("config fpga OK!\r\n"); 
		}
	} 
#endif
			
#endif
/****************************************************************************************
 @ yeshen private code part 2 end
****************************************************************************************/

	boot_device = spl_boot_device();
	debug("boot device - %d\n", boot_device);
	switch (boot_device) {
#ifdef CONFIG_SPL_RAM_DEVICE
	case BOOT_DEVICE_RAM:
		spl_ram_load_image();
		break;
#endif
#ifdef CONFIG_SPL_MMC_SUPPORT
	case BOOT_DEVICE_MMC1:
	case BOOT_DEVICE_MMC2:
	case BOOT_DEVICE_MMC2_2:
		spl_mmc_load_image();
		break;
#endif
#ifdef CONFIG_SPL_NAND_SUPPORT
	case BOOT_DEVICE_NAND:
		spl_nand_load_image();
		break;
#endif
#ifdef CONFIG_SPL_NOR_SUPPORT
	case BOOT_DEVICE_NOR:
		spl_nor_load_image();
		break;
#endif
#ifdef CONFIG_SPL_YMODEM_SUPPORT
	case BOOT_DEVICE_UART:
		spl_ymodem_load_image();
		break;
#endif
#ifdef CONFIG_SPL_SPI_SUPPORT
	case BOOT_DEVICE_SPI:
		spl_spi_load_image();		/* 从qspi加载镜像 */
		break;
#endif
#ifdef CONFIG_SPL_ETH_SUPPORT
	case BOOT_DEVICE_CPGMAC:
#ifdef CONFIG_SPL_ETH_DEVICE
		spl_net_load_image(CONFIG_SPL_ETH_DEVICE);
#else
		spl_net_load_image(NULL);
#endif
		break;
#endif
	default:
		debug("SPL: Un-supported Boot Device\n");
		hang();
	}

	switch (spl_image.os) {
	case IH_OS_U_BOOT:
		debug("Jumping to U-Boot\n");
		break;
#ifdef CONFIG_SPL_OS_BOOT
	case IH_OS_LINUX:
		debug("Jumping to Linux\n");
		spl_board_prepare_for_linux();
		jump_to_image_linux((void *)CONFIG_SYS_SPL_ARGS_ADDR);
#endif
	default:
		debug("Unsupported OS image.. Jumping nevertheless..\n");
	}

/****************************************************************************************
 @ yeshen private code part 3 begin
****************************************************************************************/
	/* 将bm.bin从qspi的YESHEN_QSPI_BM_OFFS地址读到ddr最终加载运行地址中 */
	spi_flash_read(yeshen_flash, YESHEN_QSPI_BM_OFFS,
			  	   0x100000, (void *)YESHEN_DDR_BM_OFFS);	
	asm __volatile__("dsb");
	yeshen_boot_on_cpu1();
	while (1) {
		yeshen_mdelay_nobreak(300);
		led17_blink();
	}
/****************************************************************************************
 @ yeshen private code part 3 end
****************************************************************************************/

	jump_to_image_no_args(&spl_image);		/* 启动镜像 */
}

/*
 * This requires UART clocks to be enabled.  In order for this to work the
 * caller must ensure that the gd pointer is valid.
 */
void preloader_console_init(void)
{
	gd->bd = &bdata;
	gd->baudrate = CONFIG_BAUDRATE;

	serial_init();		/* serial communications setup */

	gd->have_console = 1;

	puts("\nU-Boot SPL " PLAIN_VERSION " (" U_BOOT_DATE " - " \
			U_BOOT_TIME ")\n");
#ifdef CONFIG_SPL_DISPLAY_PRINT
	spl_display_print();
#endif
}
