#!/usr/bin/env python3
"""Read the DK UART; optionally send one explicit bridge console command."""
import argparse,os,termios,select,time,sys
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--seconds',type=float,default=30);p.add_argument('--command');p.add_argument('--port',default='/dev/cu.usbmodem0010500308693');p.add_argument('--log',default='/private/tmp/oe-cybt-le-uart.log');a=p.parse_args()
fd=os.open(a.port,os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK);old=termios.tcgetattr(fd);v=termios.tcgetattr(fd)
v[0]=v[1]=v[3]=0;v[2]=termios.CS8|termios.CREAD|termios.CLOCAL;v[4]=v[5]=termios.B115200;v[6][termios.VMIN]=v[6][termios.VTIME]=0
try:
 termios.tcsetattr(fd,termios.TCSANOW,v)
 if a.command:os.write(fd,(a.command+'\n').encode())
 end=time.monotonic()+a.seconds
 with open(a.log,'ab',buffering=0) as out:
  while time.monotonic()<end:
   if select.select([fd],[],[],.25)[0]:
    try:b=os.read(fd,8192)
    except BlockingIOError:continue
    if b:out.write(b);sys.stdout.write(b.decode(errors='replace'));sys.stdout.flush()
finally:
 try:termios.tcsetattr(fd,termios.TCSANOW,old)
 except (OSError,termios.error):pass
 os.close(fd)
