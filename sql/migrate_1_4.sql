-- =====================================================================
-- Smart Bin 1.4 - upgrade a 1.3 database (safe to run twice).
-- Adds the space kept free for the fire ball at the top of each bin.
--
-- Import in phpMyAdmin (Import tab) or:
--   C:\xampp\mysql\bin\mysql.exe -u root -p < sql\migrate_1_4.sql
-- (A fresh install with schema.sql already has it.)
-- =====================================================================
USE smart_bin;

-- 100 % full = rubbish up to this far below the fill sensor (0 = up to the sensor)
ALTER TABLE bins
  ADD COLUMN IF NOT EXISTS ball_space_cm DECIMAL(5,1) NOT NULL DEFAULT 0.0 AFTER empty_depth_cm;
