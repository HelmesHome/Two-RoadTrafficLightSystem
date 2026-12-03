#include "dht20.h"
#include "device_io_stm32.h"
#include "device_io_compat.h"
#include "scheduler.h"
#include "uart_log.h"
static DHT20Device application_sensor;
static bool sensor_configured;
static void ensure_sensor(void) {
    if(!sensor_configured) {
        sensor_configured=DHT20_Configure(&application_sensor,STM32_AppI2CBus(),0x38,3);
        if(!sensor_configured)Error_Handler();
    }
}
const DHT20_Data_t *DHT20_ApplicationLatest(void) { ensure_sensor();return DHT20_Latest(&application_sensor); }
static void report_error(const char *reason) {
    if(application_sensor.measurement.error_count==2)uart_log("[DHT20] Sensor stale (%s)\r\n",reason);
}
void DHT20_Init(void) {
    ensure_sensor();DHT20Result result=DHT20_Initialize(&application_sensor,STM32_InitDelay());
    if(result==DHT20_INIT_INCOMPLETE)uart_log("[DHT20] Calibration reset incomplete\r\n");
    else if(result!=DHT20_OK)uart_log("[DHT20] Init probe failed\r\n");
    else if((application_sensor.startup_status&0x18)!=0x18)
        uart_log("[DHT20] Calibration reset done (status=0x%02X)\r\n",application_sensor.startup_status);
    else uart_log("[DHT20] Ready (status=0x%02X)\r\n",application_sensor.startup_status);
}
void Task_DHT20_Trigger(void) {
    ensure_sensor();DHT20Result result=DHT20_Trigger(&application_sensor);
    if(result==DHT20_ALREADY_PENDING)return;
    if(result!=DHT20_OK){report_error(result==DHT20_BUS_BUSY?"bus busy":"I2C TX fail");return;}
    /* Application owns conversion timing: 10 ticks ensure >80 ms including phase. */
    if(SCH_Add_Task(Task_DHT20_Fetch_And_Print,10,0)==NO_TASK_ID) {
        DHT20_Cancel(&application_sensor);DHT20_RecordFailure(&application_sensor);
        report_error("fetch registration failed");uart_log("[DHT20] Fetch registration failed\r\n");
    }
}
void Task_DHT20_Fetch_And_Print(void) {
    ensure_sensor();DHT20Result result=DHT20_Fetch(&application_sensor);
    if(result==DHT20_NO_PENDING)return;
    if(result!=DHT20_OK) {
        const char *reason=result==DHT20_BAD_STATUS?"busy/uncalibrated":result==DHT20_BAD_CRC?"CRC mismatch":result==DHT20_BUS_BUSY?"bus busy":"I2C RX fail";
        report_error(reason);return;
    }
    const DHT20Measurement *data=DHT20_Latest(&application_sensor);
    int32_t t10=(int32_t)(data->Temperature*10.0f+(data->Temperature>=0?0.5f:-0.5f));
    int32_t h10=(int32_t)(data->Humidity*10.0f+0.5f),absolute=t10<0?-t10:t10;
    uart_log("[DHT20] T=%s%ld.%ldC H=%ld.%ld%%\r\n",t10<0?"-":"",(long)(absolute/10),(long)(absolute%10),(long)(h10/10),(long)(h10%10));
}
