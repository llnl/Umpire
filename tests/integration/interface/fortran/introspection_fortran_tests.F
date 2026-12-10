!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
! Copyright (c) 2016-26, Lawrence Livermore National Security, LLC and Umpire
! project contributors. See the COPYRIGHT file for details.
!
! SPDX-License-Identifier: (MIT)
!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!

module umpire_fortran_introspection_tests

  use iso_c_binding
  use fruit
  use umpire_mod
  implicit none

  contains

      subroutine test_introspection
          use iso_c_binding

          type(UmpireResourceManager) rm
          type(UmpireAllocator) allocator

          integer(C_INT), pointer, dimension(:) :: array
          integer(C_SIZE_T) :: memory_usage, memory_hwm, allocation_count
          integer(C_SIZE_T) :: zero

          zero = 0

          rm = rm%get_instance()
          allocator = rm%get_allocator_by_name("HOST")

          memory_usage = get_process_memory_usage()
          call assert_true(memory_usage .ge. zero)

          memory_hwm = get_process_memory_usage_hwm()
          call assert_true(memory_hwm .ge. zero)

          call allocator%allocate(array, [10])

          allocation_count = allocator%get_allocation_count()
          call assert_true(allocation_count .eq. 1)

          call allocator%deallocate(array)

          allocation_count = allocator%get_allocation_count()
          call assert_true(allocation_count .eq. 0)

          call allocator%delete()
      end subroutine test_introspection

      subroutine test_metadata_and_operations
          type(UmpireResourceManager) :: rm
          type(UmpireAllocator) :: host, pool, owner
          type(C_PTR) :: source, dest, zero_ptr
          integer(C_INT), pointer :: source_values(:), dest_values(:)
          integer(C_SIZE_T) :: bytes, initial_size, initial_count
          integer :: i

          rm = rm%get_instance()
          host = rm%get_allocator_by_name("HOST")
          pool = rm%make_allocator_quick_pool("fortran_metadata_pool", host, 4096_C_SIZE_T, 4096_C_SIZE_T)
          bytes = 16_C_SIZE_T * c_sizeof(0_C_INT)
          initial_size = pool%get_current_size()
          initial_count = pool%get_allocation_count()
          source = pool%allocate_pointer(bytes)
          dest = pool%allocate_pointer(bytes)

          call assert_true(c_associated(source))
          call assert_true(pool%get_size(source) == bytes)
          call assert_true(rm%get_size(dest) == bytes)
#if !defined(UMPIRE_ENABLE_INTROSPECTION_HEADER)
          call assert_true(rm%has_allocator(source))
          call assert_false(rm%has_allocator(C_NULL_PTR))
#endif
          owner = rm%get_allocator_for_ptr(source)
          call assert_true(pool%get_id() == owner%get_id())
          call owner%delete()
          call assert_true(pool%get_current_size() == initial_size + 2 * bytes)
          call assert_true(pool%get_allocation_count() == initial_count + 2)

          call c_f_pointer(source, source_values, [16])
          do i = 1, 16
              source_values(i) = int(i * 7, C_INT)
          enddo
          call rm%copy(dest, source, bytes)
          call c_f_pointer(dest, dest_values, [16])
          do i = 1, 16
              call assert_equals(source_values(i), dest_values(i))
          enddo

          ! The allocator-taking overload also verifies ownership survives resize.
          dest = rm%reallocate(dest, 2 * bytes, pool)
          call assert_true(rm%get_size(dest) == 2 * bytes)
          owner = rm%get_allocator_for_ptr(dest)
          call assert_true(pool%get_id() == owner%get_id())
          call owner%delete()
          call assert_true(pool%get_current_size() == initial_size + 3 * bytes)
          call assert_true(pool%get_allocation_count() == initial_count + 2)
          call c_f_pointer(dest, dest_values, [32])
          do i = 1, 16
              call assert_equals(source_values(i), dest_values(i))
          enddo
          dest = rm%reallocate(dest, bytes / 2, pool)
          call assert_true(rm%get_size(dest) == bytes / 2)
          call assert_true(pool%get_current_size() == initial_size + bytes + bytes / 2)
          call c_f_pointer(dest, dest_values, [8])
          do i = 1, 8
              call assert_equals(source_values(i), dest_values(i))
          enddo
          call rm%memset(dest, 0_C_INT)
          do i = 1, 8
              call assert_equals(0_C_INT, dest_values(i))
          enddo

          dest = rm%reallocate(dest, 0_C_SIZE_T, pool)
          nullify(dest_values)
          call assert_true(c_associated(dest))
          call assert_true(rm%get_size(dest) == 0_C_SIZE_T)
          owner = rm%get_allocator_for_ptr(dest)
          call assert_true(pool%get_id() == owner%get_id())
          call owner%delete()
          dest = rm%reallocate(dest, bytes, pool)
          call assert_true(rm%get_size(dest) == bytes)
          call pool%deallocate_pointer(dest)
          call pool%deallocate_pointer(source)
          nullify(source_values)

          zero_ptr = pool%allocate_pointer(0_C_SIZE_T)
          call assert_true(c_associated(zero_ptr))
          call assert_true(pool%get_size(zero_ptr) == 0_C_SIZE_T)
          call assert_true(pool%get_allocation_count() == initial_count + 1)
          call pool%deallocate_pointer(zero_ptr)
          call assert_true(pool%get_current_size() == initial_size)
          call assert_true(pool%get_allocation_count() == initial_count)
          call pool%delete()
          call host%delete()
      end subroutine test_metadata_and_operations

end module umpire_fortran_introspection_tests

program fortran_test
  use fruit
  use umpire_fortran_introspection_tests

  implicit none
  logical ok

  call init_fruit

  call test_introspection
  call test_metadata_and_operations

  call fruit_summary
  call fruit_finalize

  call is_all_successful(ok)
  if (.not. ok) then
    call exit(1)
  endif
end program fortran_test
