# Cho pytest import các module của app (link, bert, ...) khi chạy từ bất kỳ thư mục nào.
import os, sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
