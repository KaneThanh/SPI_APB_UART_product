/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : usbd_cdc_if.c
  * @version        : v2.0_Cube
  * @brief          : Usb device for Virtual Com Port.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "usbd_cdc_if.h"

/* USER CODE BEGIN INCLUDE */
#include <string.h>

/* USER CODE END INCLUDE */

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* Private variables ---------------------------------------------------------*/

/* USER CODE END PV */

/** @addtogroup STM32_USB_OTG_DEVICE_LIBRARY
  * @brief Usb device library.
  * @{
  */

/** @addtogroup USBD_CDC_IF
  * @{
  */

/** @defgroup USBD_CDC_IF_Private_TypesDefinitions USBD_CDC_IF_Private_TypesDefinitions
  * @brief Private types.
  * @{
  */

/* USER CODE BEGIN PRIVATE_TYPES */

/* USER CODE END PRIVATE_TYPES */

/**
  * @}
  */

/** @defgroup USBD_CDC_IF_Private_Defines USBD_CDC_IF_Private_Defines
  * @brief Private defines.
  * @{
  */

/* USER CODE BEGIN PRIVATE_DEFINES */
/* USER CODE END PRIVATE_DEFINES */

/**
  * @}
  */

/** @defgroup USBD_CDC_IF_Private_Macros USBD_CDC_IF_Private_Macros
  * @brief Private macros.
  * @{
  */

/* USER CODE BEGIN PRIVATE_MACRO */

/* USER CODE END PRIVATE_MACRO */

/**
  * @}
  */

/** @defgroup USBD_CDC_IF_Private_Variables USBD_CDC_IF_Private_Variables
  * @brief Private variables.
  * @{
  */
/* Create buffer for reception and transmission           */
/* It's up to user to redefine and/or remove those define */
/** Received data over USB are stored in this buffer      */
uint8_t UserRxBufferFS[APP_RX_DATA_SIZE];

/** Data to send over USB CDC are stored in this buffer   */
uint8_t UserTxBufferFS[APP_TX_DATA_SIZE];

/* USER CODE BEGIN PRIVATE_VARIABLES */
/* Vòng đệm byte PC gửi xuống: ngắt USB (CDC_Receive_FS) ghi, vòng chính (CDC_GetChar) đọc.
 * Một bên ghi head, một bên ghi tail nên không cần khoá; head/tail đếm tràn tự nhiên, & (size-1) lấy chỉ số. */
#define CDC_RX_RING 1024u
#define CDC_PKT     64u                 /* gói OUT lớn nhất (USB FS bulk) */
static volatile uint8_t cdc_rx_paused;  /* 1: vòng gần đầy, chưa nhận gói mới (USB tự NAK, không mất byte) */
static volatile uint8_t cdc_dtr;        /* 1: PC đã mở cổng (DTR) */
static uint8_t cdc_rx_ring[CDC_RX_RING];
static volatile uint32_t cdc_rx_head, cdc_rx_tail;
/* Line coding mặc định 115200 8N1 (dwDTERate LE, 1 stop, không parity, 8 bit) cho tới khi PC đặt giá trị khác. */
static uint8_t line_coding[7] = { 0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x08 };

/* USER CODE END PRIVATE_VARIABLES */

/**
  * @}
  */

/** @defgroup USBD_CDC_IF_Exported_Variables USBD_CDC_IF_Exported_Variables
  * @brief Public variables.
  * @{
  */

extern USBD_HandleTypeDef hUsbDeviceFS;

/* USER CODE BEGIN EXPORTED_VARIABLES */

/* USER CODE END EXPORTED_VARIABLES */

/**
  * @}
  */

/** @defgroup USBD_CDC_IF_Private_FunctionPrototypes USBD_CDC_IF_Private_FunctionPrototypes
  * @brief Private functions declaration.
  * @{
  */

static int8_t CDC_Init_FS(void);
static int8_t CDC_DeInit_FS(void);
static int8_t CDC_Control_FS(uint8_t cmd, uint8_t* pbuf, uint16_t length);
static int8_t CDC_Receive_FS(uint8_t* pbuf, uint32_t *Len);

/* USER CODE BEGIN PRIVATE_FUNCTIONS_DECLARATION */

/* USER CODE END PRIVATE_FUNCTIONS_DECLARATION */

/**
  * @}
  */

USBD_CDC_ItfTypeDef USBD_Interface_fops_FS =
{
  CDC_Init_FS,
  CDC_DeInit_FS,
  CDC_Control_FS,
  CDC_Receive_FS
};

/* Private functions ---------------------------------------------------------*/
/**
  * @brief  Initializes the CDC media low layer over the FS USB IP
  * @retval USBD_OK if all operations are OK else USBD_FAIL
  */
static int8_t CDC_Init_FS(void)
{
  /* USER CODE BEGIN 3 */
  /* Set Application Buffers */
  USBD_CDC_SetTxBuffer(&hUsbDeviceFS, UserTxBufferFS, 0);
  USBD_CDC_SetRxBuffer(&hUsbDeviceFS, UserRxBufferFS);
  cdc_dtr = 0;
  return (USBD_OK);
  /* USER CODE END 3 */
}

/**
  * @brief  DeInitializes the CDC media low layer
  * @retval USBD_OK if all operations are OK else USBD_FAIL
  */
static int8_t CDC_DeInit_FS(void)
{
  /* USER CODE BEGIN 4 */
  cdc_dtr = 0;                          /* rút cáp / reset bus: coi như PC đóng cổng */
  return (USBD_OK);
  /* USER CODE END 4 */
}

/**
  * @brief  Manage the CDC class requests
  * @param  cmd: Command code
  * @param  pbuf: Buffer containing command data (request parameters)
  * @param  length: Number of data to be sent (in bytes)
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAIL
  */
static int8_t CDC_Control_FS(uint8_t cmd, uint8_t* pbuf, uint16_t length)
{
  /* USER CODE BEGIN 5 */
  switch(cmd)
  {
    case CDC_SEND_ENCAPSULATED_COMMAND:

    break;

    case CDC_GET_ENCAPSULATED_RESPONSE:

    break;

    case CDC_SET_COMM_FEATURE:

    break;

    case CDC_GET_COMM_FEATURE:

    break;

    case CDC_CLEAR_COMM_FEATURE:

    break;

  /*******************************************************************************/
  /* Line Coding Structure                                                       */
  /*-----------------------------------------------------------------------------*/
  /* Offset | Field       | Size | Value  | Description                          */
  /* 0      | dwDTERate   |   4  | Number |Data terminal rate, in bits per second*/
  /* 4      | bCharFormat |   1  | Number | Stop bits                            */
  /*                                        0 - 1 Stop bit                       */
  /*                                        1 - 1.5 Stop bits                    */
  /*                                        2 - 2 Stop bits                      */
  /* 5      | bParityType |  1   | Number | Parity                               */
  /*                                        0 - None                             */
  /*                                        1 - Odd                              */
  /*                                        2 - Even                             */
  /*                                        3 - Mark                             */
  /*                                        4 - Space                            */
  /* 6      | bDataBits  |   1   | Number Data bits (5, 6, 7, 8 or 16).          */
  /*******************************************************************************/
    /* Lưu rồi trả lại line coding PC đặt: usbser/.NET SerialPort đọc lại sau khi đặt, trả rác thì có thể lỗi mở COM.
     * Tốc độ không có ý nghĩa với USB CDC, chỉ cần trả giá trị hợp lệ. */
    case CDC_SET_LINE_CODING:
      if (length >= sizeof line_coding) memcpy(line_coding, pbuf, sizeof line_coding);
    break;

    case CDC_GET_LINE_CODING:
      memcpy(pbuf, line_coding, sizeof line_coding);
    break;

    /* Không có pha dữ liệu: thư viện truyền chính gói setup qua pbuf; bit 0 của wValue là DTR. */
    case CDC_SET_CONTROL_LINE_STATE:
      cdc_dtr = (uint8_t)(((USBD_SetupReqTypedef *)pbuf)->wValue & 1u);
    break;

    case CDC_SEND_BREAK:

    break;

  default:
    break;
  }

  return (USBD_OK);
  /* USER CODE END 5 */
}

/**
  * @brief  Data received over USB OUT endpoint are sent over CDC interface
  *         through this function.
  *
  *         @note
  *         This function will issue a NAK packet on any OUT packet received on
  *         USB endpoint until exiting this function. If you exit this function
  *         before transfer is complete on CDC interface (ie. using DMA controller)
  *         it will result in receiving more data while previous ones are still
  *         not sent.
  *
  * @param  Buf: Buffer of data to be received
  * @param  Len: Number of data received (in bytes)
  * @retval Result of the operation: USBD_OK if all operations are OK else USBD_FAIL
  */
static int8_t CDC_Receive_FS(uint8_t* Buf, uint32_t *Len)
{
  /* USER CODE BEGIN 6 */
  /* Chỉ nhận gói kế khi vòng còn chỗ cho cả một gói; không thì để USB NAK, CDC_RxResume nhận tiếp sau.
   * Nhờ vậy không bao giờ bỏ byte của PC. */
  uint32_t h = cdc_rx_head;
  for (uint32_t i = 0; i < *Len; i++) cdc_rx_ring[(h + i) & (CDC_RX_RING - 1u)] = Buf[i];
  cdc_rx_head = h + *Len;
  USBD_CDC_SetRxBuffer(&hUsbDeviceFS, &Buf[0]);
  if (CDC_RX_RING - (cdc_rx_head - cdc_rx_tail) >= CDC_PKT) USBD_CDC_ReceivePacket(&hUsbDeviceFS);
  else cdc_rx_paused = 1;
  return (USBD_OK);
  /* USER CODE END 6 */
}

/**
  * @brief  CDC_Transmit_FS
  *         Data to send over USB IN endpoint are sent over CDC interface
  *         through this function.
  *         @note
  *
  *
  * @param  Buf: Buffer of data to be sent
  * @param  Len: Number of data to be sent (in bytes)
  * @retval USBD_OK if all operations are OK else USBD_FAIL or USBD_BUSY
  */
uint8_t CDC_Transmit_FS(uint8_t* Buf, uint16_t Len)
{
  uint8_t result = USBD_OK;
  /* USER CODE BEGIN 7 */
  USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef*)hUsbDeviceFS.pClassData;
  /* hcdc = NULL khi USB chưa enumerate hoặc đã rút cáp: coi như bận, không đọc con trỏ rỗng. */
  if (hcdc == NULL || hcdc->TxState != 0){
    return USBD_BUSY;
  }
  USBD_CDC_SetTxBuffer(&hUsbDeviceFS, Buf, Len);
  result = USBD_CDC_TransmitPacket(&hUsbDeviceFS);
  /* USER CODE END 7 */
  return result;
}

/* USER CODE BEGIN PRIVATE_FUNCTIONS_IMPLEMENTATION */
/* 1 byte PC gửi, -1 nếu vòng rỗng. Không chặn: app_step gọi mỗi vòng. */
int CDC_GetChar(void)
{
  uint32_t t = cdc_rx_tail;
  if (cdc_rx_head == t) return -1;
  uint8_t c = cdc_rx_ring[t & (CDC_RX_RING - 1u)];
  /* Đọc xong byte rồi mới nhả ô: rào ngăn compiler/CPU dời việc đọc ra sau lệnh tăng tail,
   * nếu không ISR có thể ghi đè ô đó (vòng đang đầy) trước khi kịp đọc. */
  __DMB();
  cdc_rx_tail = t + 1u;
  return c;
}

/* Gửi buf nếu USB rảnh; trả 1 nếu nhận gửi, 0 nếu lần gửi trước chưa xong (hoặc chưa nối PC).
 * Chép vào UserTxBufferFS vì USB đọc bộ đệm SAU khi hàm trả về, người gọi được dùng lại buf ngay.
 * Kiểm tra rảnh rồi mới chép: chỉ ngắt USB xoá TxState (bận -> rảnh), nên kiểm tra xong là chắc chắn. */
uint8_t CDC_TrySend(const uint8_t *buf, uint16_t len)
{
  USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef*)hUsbDeviceFS.pClassData;
  if (hcdc == NULL || hcdc->TxState != 0 || len > APP_TX_DATA_SIZE) return 0;
  memcpy(UserTxBufferFS, buf, len);
  return CDC_Transmit_FS(UserTxBufferFS, len) == USBD_OK;
}

/* Gọi từ vòng chính sau khi đọc: nếu đã tạm dừng nhận và nay đủ chỗ thì nhận gói tiếp.
 * Tắt ngắt USB quanh lệnh để không chen với CDC_Receive_FS. */
void CDC_RxResume(void)
{
  if (!cdc_rx_paused || CDC_RX_RING - (cdc_rx_head - cdc_rx_tail) < CDC_PKT) return;
  HAL_NVIC_DisableIRQ(USB_LP_CAN1_RX0_IRQn);
  cdc_rx_paused = 0;
  USBD_CDC_ReceivePacket(&hUsbDeviceFS);
  HAL_NVIC_EnableIRQ(USB_LP_CAN1_RX0_IRQn);
}

/* 1 khi đã enumerate và PC mở cổng (DTR = 1): chỉ lúc đó mới gửi (kế hoạch task S2). */
uint8_t CDC_IsOpen(void)
{
  return hUsbDeviceFS.pClassData != NULL && cdc_dtr;
}

/* USER CODE END PRIVATE_FUNCTIONS_IMPLEMENTATION */

/**
  * @}
  */

/**
  * @}
  */
