// The bus on an ESP32, with the ESP-IDF I2C master driver
#ifdef USE_ESP32
#include "Bus.h"
#include "esphome/core/log.h"
#include <driver/i2c_master.h>

namespace esphome
{
    namespace sprocklet
    {
        static const char *const TAG = "sprocklet";
        static const int TRANSACTION_TIMEOUT_MS = 50; // plus the time the data takes
        static const int BYTES_PER_MS = 8;            // at 100 kHz, rounded down
        static i2c_master_dev_handle_t device = nullptr;

        // The driver has no "write, then several separate reads", and logs an error for every missing
        // acknowledge in its normal calls, which is how we wait for a cog to boot. So: list the steps.
        static Bus::Result run(i2c_operation_job_t *jobs, size_t count, int timeoutMs)
        {
            if (device == nullptr)
            {
                return Bus::FAILED;
            }
            switch (i2c_master_execute_defined_operations(device, jobs, count, timeoutMs))
            {
            case ESP_OK:
                return Bus::OK;
            case ESP_ERR_INVALID_STATE:
            case ESP_ERR_INVALID_RESPONSE:
                return Bus::NOT_ACKNOWLEDGED;
            case ESP_ERR_TIMEOUT:
                return Bus::TIMEOUT;
            default:
                return Bus::FAILED;
            }
        }

        static i2c_operation_job_t step(i2c_master_command_t command)
        {
            i2c_operation_job_t job{};
            job.command = command;
            return job;
        }

        static i2c_operation_job_t writeStep(const uint8_t *data, size_t count)
        {
            i2c_operation_job_t job = step(I2C_MASTER_CMD_WRITE);
            job.write.ack_check = true;
            job.write.data = const_cast<uint8_t *>(data);
            job.write.total_bytes = count;
            return job;
        }

        static i2c_operation_job_t readStep(uint8_t *data, size_t count, i2c_ack_value_t ack)
        {
            i2c_operation_job_t job = step(I2C_MASTER_CMD_READ);
            job.read.ack_value = ack;
            job.read.data = data;
            job.read.total_bytes = count;
            return job;
        }

        bool Bus::begin(uint8_t sda, uint8_t scl)
        {
            i2c_master_bus_config_t busConfig{};
            busConfig.i2c_port = -1; // any free one
            busConfig.sda_io_num = (gpio_num_t)sda;
            busConfig.scl_io_num = (gpio_num_t)scl;
            busConfig.clk_source = I2C_CLK_SRC_DEFAULT;
            busConfig.glitch_ignore_cnt = 7;
            i2c_master_bus_handle_t bus = nullptr;
            esp_err_t err = i2c_new_master_bus(&busConfig, &bus);
            if (err == ESP_OK)
            {
                i2c_device_config_t deviceConfig{};
                deviceConfig.dev_addr_length = I2C_ADDR_BIT_LEN_7;
                deviceConfig.device_address = I2C_DEVICE_ADDRESS_NOT_USED; // we send it ourselves
                deviceConfig.scl_speed_hz = CLOCK_HZ;
                deviceConfig.scl_wait_us = CLOCK_STRETCH_LIMIT_US;
                err = i2c_master_bus_add_device(bus, &deviceConfig, &device);
            }
            if (err != ESP_OK)
            {
                ESP_LOGE(TAG, "I2C setup failed: %s", esp_err_to_name(err));
            }
            return err == ESP_OK;
        }

        Bus::Result Bus::transfer(uint8_t address, const uint8_t *writeData, size_t writeCount,
                                  uint8_t *readData, size_t readCount)
        {
            const uint8_t writeTarget = address << 1 | I2C_MASTER_WRITE;
            const uint8_t readTarget = address << 1 | I2C_MASTER_READ;
            i2c_operation_job_t jobs[8];
            size_t n = 0;
            if (writeCount != 0 || readCount == 0)
            {
                jobs[n++] = step(I2C_MASTER_CMD_START);
                jobs[n++] = writeStep(&writeTarget, 1);
                if (writeCount != 0)
                {
                    jobs[n++] = writeStep(writeData, writeCount);
                }
            }
            if (readCount != 0)
            {
                jobs[n++] = step(I2C_MASTER_CMD_START);
                jobs[n++] = writeStep(&readTarget, 1);
                if (readCount > 1)
                {
                    jobs[n++] = readStep(readData, readCount - 1, I2C_ACK_VAL);
                }
                jobs[n++] = readStep(readData + readCount - 1, 1, I2C_NACK_VAL);
            }
            jobs[n++] = step(I2C_MASTER_CMD_STOP);
            return run(jobs, n, TRANSACTION_TIMEOUT_MS + (writeCount + readCount) / BYTES_PER_MS);
        }
    }
}
#endif
